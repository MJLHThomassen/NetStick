interface Board {
  name: string;
}

/** The boards that firmware can be for, by their name in a release. */
export const BOARDS: Record<string, Board> = {
  t_dongle_s3: { name: "LilyGO T-Dongle-S3" },
  s3_zero: { name: "Waveshare ESP32-S3-Zero" },
  generic_8mb: { name: "Other ESP32-S3, 8 MB or more" },
  generic: { name: "Other ESP32-S3, 4 MB" },
};
