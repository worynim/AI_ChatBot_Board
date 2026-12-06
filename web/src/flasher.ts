import {
  ESPLoader,
  Transport,
  type FlashFreqValues,
  type FlashModeValues,
  type FlashSizeValues,
  type IEspLoaderTerminal,
} from "esptool-js";
import SparkMD5 from "spark-md5";
import { serial as webUsbSerial } from "web-serial-polyfill";
import type { FlashStrings } from "./i18n";
import { fetchImage } from "./manifest";
import { resetIntoApp } from "./reset";
import type { ManifestProject } from "./types";

export type FlashStage = "port" | "connect" | "download" | "write" | "reset";

export interface FlashRequest {
  project: ManifestProject;
  /** 현재 언어로 표시할 프로젝트 이름 */
  displayName: string;
  eraseAll: boolean;
  verifyMd5: boolean;
  baudrate: number;
  /** Web Serial 대신 WebUSB(CDC-ACM)로 포트를 연다 (Android 우회 모드) */
  useWebUsb?: boolean;
  messages: FlashStrings;
  onLog: (line: string) => void;
  onStage: (stage: FlashStage) => void;
  onProgress: (ratio: number, label: string) => void;
  onChip: (chip: string) => void;
}

/** Web Serial 지원 여부 (HTTPS + Chrome/Edge 데스크톱, Android Chrome 148+) */
export function isSerialSupported(): boolean {
  return (
    typeof navigator !== "undefined" &&
    window.isSecureContext &&
    typeof navigator.serial?.requestPort === "function"
  );
}

/** WebUSB(CDC-ACM) 우회 모드 사용 가능 여부 */
export function isWebUsbAvailable(): boolean {
  return (
    typeof navigator !== "undefined" &&
    window.isSecureContext &&
    typeof navigator.usb?.requestDevice === "function"
  );
}

const fileNameOf = (path: string): string => path.split("/").pop() ?? path;

/**
 * Web Serial + esptool-js 로 프로젝트 이미지를 manifest 의 오프셋 그대로 기록한다.
 * ESP-IDF build/flash_args 와 같은 구성이라 NVS(0x9000~)는 건드리지 않고, Wi-Fi 등 설정이 남는다.
 */
export async function flashProject(request: FlashRequest): Promise<void> {
  const { project, displayName, eraseAll, verifyMd5, baudrate, messages } = request;

  request.onStage("port");
  request.onLog(request.useWebUsb ? messages.webUsbMode : messages.portPrompt);
  const port = request.useWebUsb
    ? ((await webUsbSerial.requestPort()) as unknown as SerialPort)
    : await navigator.serial.requestPort();

  const transport = new Transport(port, true);
  const terminal: IEspLoaderTerminal = {
    clean: () => undefined,
    write: (data: string) => request.onLog(data.replace(/\n$/, "")),
    writeLine: (data: string) => request.onLog(data.replace(/\n$/, "")),
  };

  const loader = new ESPLoader({
    transport,
    baudrate,
    romBaudrate: 115200,
    terminal,
    debugLogging: false,
  });

  try {
    request.onStage("connect");
    request.onLog(messages.connecting);
    const chip = await loader.main();
    request.onChip(chip);
    request.onLog(messages.chipDetected(chip));

    if (!/ESP32-C3/i.test(chip)) {
      throw new Error(messages.chipUnsupported(chip));
    }

    request.onStage("download");
    const plan = project.images.map((image) => ({ image, address: Number.parseInt(image.offset, 16) }));
    const totalBytes = plan.reduce((sum, { image }) => sum + image.size, 0);
    let downloaded = 0;
    const files: { data: Uint8Array; address: number }[] = [];

    for (const { image, address } of plan) {
      const data = await fetchImage(image);
      downloaded += data.length;
      files.push({ data, address });
      request.onProgress(downloaded / totalBytes, messages.preparing(fileNameOf(image.path)));
      request.onLog(messages.imageReady(image.offset, fileNameOf(image.path), data.length));
    }

    request.onStage("write");
    request.onLog(messages.flashStart(displayName, project.version, files.length, eraseAll));

    await loader.writeFlash({
      fileArray: files,
      flashMode: project.flash.mode.toLowerCase() as FlashModeValues,
      flashFreq: project.flash.freq.toLowerCase() as FlashFreqValues,
      flashSize: project.flash.size.toUpperCase() as FlashSizeValues,
      eraseAll,
      compress: true,
      reportProgress: (fileIndex, written, total) => {
        const image = plan[fileIndex]?.image;
        if (!image) return;
        const previous = plan.slice(0, fileIndex).reduce((sum, item) => sum + item.image.size, 0);
        const ratio = (previous + (written / Math.max(total, 1)) * image.size) / totalBytes;
        request.onProgress(
          Math.min(1, ratio),
          messages.writing(fileIndex + 1, files.length, fileNameOf(image.path)),
        );
      },
      calculateMD5Hash: verifyMd5
        ? (image: Uint8Array) => SparkMD5.ArrayBuffer.hash(image.buffer as ArrayBuffer)
        : undefined,
    });

    request.onProgress(1, messages.rebooting);
    request.onStage("reset");
    request.onLog(messages.flashDone);
    try {
      // esptool-js의 after("hard_reset")은 USB-Serial/JTAG에서 리셋되지 않으므로
      // RTC WDT 리셋(C3) 또는 USB-JTAG/클래식 리셋을 사용한다.
      const resetMethod = await resetIntoApp(loader, transport, port);
      request.onLog(messages.resetSent(resetMethod));
    } catch (error) {
      request.onLog(messages.resetFailed(error instanceof Error ? error.message : String(error)));
    }
  } finally {
    try {
      await transport.disconnect();
    } catch {
      // 이미 분리된 포트는 무시
    }
  }
}
