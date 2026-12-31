interface Board {
  name: string;
  /** The name that the firmware sends to the server. */
  reported?: string;
  /** True if the files in the board itself are erased when it still has firmware 0.8 or older. */
  erases: boolean;
}

/** The boards that firmware can be for, by their name in a release. */
export const BOARDS: Record<string, Board> = {
  t_dongle_s3: { name: "LilyGO T-Dongle-S3", reported: "T-Dongle-S3", erases: false },
  s3_zero: { name: "Waveshare ESP32-S3-Zero", reported: "ESP32-S3-Zero", erases: true },
  generic_8mb: { name: "Other ESP32-S3, 8 MB or more", erases: true },
  generic: { name: "Other ESP32-S3, 4 MB", erases: true },
};
