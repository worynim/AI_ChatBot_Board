/** 저장소 정보 (README 링크 생성에 사용) */
export const REPOSITORY_URL = "https://github.com/worynim/AI_ChatBot_Board";
export const REPOSITORY_BRANCH = "main";

/** 웹 플래셔 버전 (web/package.json의 version을 빌드 시 주입) */
export const WEB_VERSION: string = __APP_VERSION__;

/** 프로젝트 README 링크 (GitHub) */
export function readmeUrl(readmePath: string): string {
  return `${REPOSITORY_URL}/blob/${REPOSITORY_BRANCH}/${readmePath.split("/").map(encodeURIComponent).join("/")}`;
}
