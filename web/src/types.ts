export interface ManifestImage {
  offset: string;
  path: string;
  size: number;
  sha256: string;
}

/** firmware/manifest.json 의 프로젝트 항목 (tools/collect-firmware.mjs 가 생성) */
export interface ManifestProject {
  id: string;
  name: string;
  nameEn?: string;
  version: string;
  icon: string;
  order: number;
  /** 저장소 최상위 기준 README 경로 */
  readme: string;
  description: string;
  descriptionEn?: string;
  note?: string;
  noteEn?: string;
  flash: { mode: string; freq: string; size: string };
  builtAt: string;
  images: ManifestImage[];
}

export interface Manifest {
  schemaVersion: number;
  generatedAt: string;
  chip: string;
  board: string;
  projects: ManifestProject[];
}
