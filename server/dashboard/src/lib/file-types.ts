import type { SolidIcon } from "./icons.ts";

interface FileType {
  icon: SolidIcon;
  /** Background for a file without a preview. */
  color: string;
}

// Most types have the same colors on the screen of the stick.
const TYPES: [extensions: RegExp, type: FileType][] = [
  [/\.(png|jpe?g|gif|webp|avif|bmp|ico|svg|heic|tiff?)$/i, { icon: "picture", color: "var(--teal)" }],
  [/\.(mp4|m4v|webm|ogv|mov|mkv|avi|mpe?g)$/i, { icon: "video", color: "var(--accent-fill)" }],
  [/\.(pdf|txt|md|csv|log|json|xml|html?|css|js|ya?ml|ini|docx?|odt|rtf|xlsx?|ods|pptx?)$/i, { icon: "document", color: "var(--pink)" }],
  [/\.(mp3|wav|flac|og[ga]|opus|weba|m4a|aac|wma|midi?)$/i, { icon: "music", color: "var(--sand)" }],
  [/\.(stl|3mf|obj|step|stp|gcode|nc|ngc|tap)$/i, { icon: "model", color: "var(--lime)" }],
  [/\.(jef|sew|pes|pec|dst|exp|vp3|vip|hus|xxx|vf3|shv)$/i, { icon: "file", color: "var(--teal)" }],
];
const OTHER: FileType = { icon: "file", color: "var(--yellow)" };

export const typeOf = (name: string): FileType => TYPES.find(([extensions]) => extensions.test(name))?.[1] ?? OTHER;
