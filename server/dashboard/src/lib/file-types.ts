import type { SolidIcon } from "./icons.ts";

interface FileType {
  icon: SolidIcon;
  /** Background for a file without a preview. */
  color: string;
}

// Documents, sound and 3D files have the same colors on the screen of the stick.
const TYPES: [extensions: RegExp, type: FileType][] = [
  [/\.(pdf|txt|md|csv|log|docx?|odt|rtf)$/i, { icon: "document", color: "var(--pink)" }],
  [/\.(mp3|wav|flac|ogg|m4a|aac|midi?)$/i, { icon: "music", color: "var(--sand)" }],
  [/\.(stl|3mf|obj|step|stp|gcode|nc|ngc|tap)$/i, { icon: "model", color: "var(--lime)" }],
  [/\.(jef|sew|pes|pec|dst|exp|vp3|vip|hus|xxx|vf3|shv)$/i, { icon: "file", color: "var(--teal)" }],
];
const OTHER: FileType = { icon: "file", color: "var(--yellow)" };

export const typeOf = (name: string): FileType => TYPES.find(([extensions]) => extensions.test(name))?.[1] ?? OTHER;
