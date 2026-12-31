interface Board {
  name: string;
  /** The flash memory that the firmware needs, in MB. */
  flashMb: number;
}

/** The boards that firmware can be for, by their name in a release. */
export const BOARDS: Record<string, Board> = {
  t_dongle_s3: { name: "LilyGO T-Dongle-S3", flashMb: 16 },
  s3_zero: { name: "Waveshare ESP32-S3-Zero", flashMb: 4 },
  generic_8mb: { name: "Other ESP32-S3, 8 MB or more", flashMb: 8 },
  generic: { name: "Other ESP32-S3, 4 MB", flashMb: 4 },
};
