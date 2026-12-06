#!/usr/bin/env node
/**
 * 웹 플래셔용 펌웨어 수집 스크립트
 *
 * firmware/projects.json 에 적힌 각 프로젝트의 ESP-IDF 빌드 폴더(buildDir)에서
 * flash_args 가 가리키는 .bin 들을 firmware/<id>/ 로 복사하고,
 * 웹 플래셔가 읽는 firmware/manifest.json 을 만듭니다.
 *
 * 사용법 (저장소 최상위에서):
 *   node tools/collect-firmware.mjs                     # 전체 수집 + manifest 생성
 *   node tools/collect-firmware.mjs --project AI-ChatBot  # 한 프로젝트만 다시 수집
 *   node tools/collect-firmware.mjs --check             # CI: 커밋된 manifest·바이너리 검증
 */
import fs from "node:fs";
import path from "node:path";
import crypto from "node:crypto";
import { fileURLToPath } from "node:url";

const ROOT = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const FIRMWARE_DIR = path.join(ROOT, "firmware");
const META_PATH = path.join(FIRMWARE_DIR, "projects.json");
const MANIFEST_PATH = path.join(FIRMWARE_DIR, "manifest.json");
const TARGET = "esp32c3";

const argv = process.argv.slice(2);
const CHECK = argv.includes("--check");
const projectIdx = argv.indexOf("--project");
const PROJECT_FILTER = projectIdx >= 0 ? argv[projectIdx + 1] : null;

const readJson = (file) => JSON.parse(fs.readFileSync(file, "utf8"));
const sha256 = (buf) => crypto.createHash("sha256").update(buf).digest("hex");
const toPosix = (p) => p.split(path.sep).join("/");

/** build/flash_args → { flash: {mode,freq,size}, images: [{offset, file}] } */
function parseFlashArgs(file) {
  const lines = fs.readFileSync(file, "utf8").split("\n").map((l) => l.trim()).filter(Boolean);
  const opts = lines[0].split(/\s+/);
  const opt = (name) => opts[opts.indexOf(name) + 1];
  const flash = { mode: opt("--flash-mode"), freq: opt("--flash-freq"), size: opt("--flash-size") };
  const images = lines.slice(1).map((line) => {
    const [offset, file] = line.split(/\s+/);
    return { offset: `0x${Number.parseInt(offset, 16).toString(16)}`, file };
  });
  images.sort((a, b) => Number.parseInt(a.offset, 16) - Number.parseInt(b.offset, 16));
  return { flash, images };
}

/** 프로젝트 하나를 빌드 폴더에서 firmware/<id>/ 로 복사하고 manifest 항목을 돌려준다 */
function collectProject(project) {
  const buildDir = path.join(ROOT, project.buildDir);
  const flashArgsPath = path.join(buildDir, "flash_args");
  const descPath = path.join(buildDir, "project_description.json");
  if (!fs.existsSync(flashArgsPath) || !fs.existsSync(descPath)) {
    throw new Error(`${project.id}: 빌드 결과가 없습니다 (${project.buildDir}). 먼저 빌드하세요.`);
  }

  const desc = readJson(descPath);
  if (desc.target !== TARGET) {
    throw new Error(`${project.id}: 빌드 타깃이 ${desc.target} 입니다 (${TARGET} 이어야 함).`);
  }
  // 폴더를 옮기기 전에 만든 build/ 일 수 있으니 알려 준다 (바이너리는 그대로 수집)
  if (path.resolve(desc.project_path) !== path.dirname(buildDir)) {
    console.warn(`! ${project.id}: build/ 가 다른 경로(${desc.project_path})에서 만들어졌습니다. 최신 소스인지 확인하세요.`);
  }

  const { flash, images } = parseFlashArgs(flashArgsPath);
  const outDir = path.join(FIRMWARE_DIR, project.id);
  fs.rmSync(outDir, { recursive: true, force: true });
  fs.mkdirSync(outDir, { recursive: true });

  const appBin = path.join(buildDir, `${desc.project_name}.bin`);
  const entries = images.map(({ offset, file }) => {
    const data = fs.readFileSync(path.join(buildDir, file));
    const name = path.basename(file);
    fs.writeFileSync(path.join(outDir, name), data);
    return { offset, path: toPosix(path.relative(ROOT, path.join(outDir, name))), size: data.length, sha256: sha256(data) };
  });

  const { buildDir: _buildDir, ...meta } = project;
  return {
    ...meta,
    version: project.version ?? desc.project_version,
    flash,
    builtAt: fs.statSync(appBin).mtime.toISOString(),
    images: entries,
  };
}

function formatBytes(bytes) {
  return bytes >= 1024 * 1024 ? `${(bytes / 1024 / 1024).toFixed(2)} MB` : `${Math.round(bytes / 1024)} KB`;
}

/** 커밋된 manifest 가 projects.json·바이너리와 맞는지 검사 */
function validate(meta) {
  const errors = [];
  if (!fs.existsSync(MANIFEST_PATH)) return ["firmware/manifest.json 이 없습니다."];
  const manifest = readJson(MANIFEST_PATH);
  const metaIds = meta.projects.map((p) => p.id).sort().join(",");
  const manifestIds = manifest.projects.map((p) => p.id).sort().join(",");
  if (metaIds !== manifestIds) errors.push(`프로젝트 목록 불일치: projects.json [${metaIds}] ≠ manifest [${manifestIds}]`);

  for (const project of manifest.projects) {
    if (!project.images?.length) errors.push(`${project.id}: 이미지가 없습니다.`);
    for (const image of project.images ?? []) {
      const file = path.join(ROOT, image.path);
      if (!fs.existsSync(file)) {
        errors.push(`${project.id}: 파일 없음 ${image.path}`);
        continue;
      }
      const data = fs.readFileSync(file);
      if (data.length !== image.size || sha256(data) !== image.sha256) {
        errors.push(`${project.id}: 크기/SHA-256 불일치 ${image.path}`);
      }
    }
  }
  return errors;
}

function main() {
  const meta = readJson(META_PATH);

  if (CHECK) {
    const errors = validate(meta);
    if (errors.length) {
      for (const error of errors) console.error(`✗ ${error}`);
      process.exit(1);
    }
    console.log("✓ firmware/manifest.json 검증 통과");
    return;
  }

  if (PROJECT_FILTER && !meta.projects.some((p) => p.id === PROJECT_FILTER)) {
    throw new Error(`projects.json 에 없는 프로젝트: ${PROJECT_FILTER}`);
  }

  // --project 일 때 나머지 프로젝트는 기존 manifest 항목을 그대로 쓴다
  const previous = fs.existsSync(MANIFEST_PATH) ? readJson(MANIFEST_PATH).projects : [];
  const projects = meta.projects
    .map((project) => {
      if (PROJECT_FILTER && project.id !== PROJECT_FILTER) {
        const kept = previous.find((p) => p.id === project.id);
        if (!kept) throw new Error(`${project.id}: 기존 manifest 에 없습니다. --project 없이 전체 수집하세요.`);
        return { ...kept, ...Object.fromEntries(Object.entries(project).filter(([key]) => key !== "buildDir")) };
      }
      return collectProject(project);
    })
    .sort((a, b) => a.order - b.order);

  const manifest = {
    schemaVersion: meta.schemaVersion,
    generatedAt: new Date().toISOString(),
    chip: meta.chip,
    board: meta.board,
    projects,
  };
  fs.writeFileSync(MANIFEST_PATH, `${JSON.stringify(manifest, null, 2)}\n`);

  for (const project of projects) {
    const total = project.images.reduce((sum, image) => sum + image.size, 0);
    console.log(`${project.id.padEnd(16)} v${String(project.version).padEnd(8)} ${project.images.length}개 이미지 · ${formatBytes(total)}`);
  }
  console.log(`→ firmware/manifest.json (${projects.length}개 프로젝트)`);
}

try {
  main();
} catch (error) {
  console.error(`✗ ${error.message}`);
  process.exit(1);
}
