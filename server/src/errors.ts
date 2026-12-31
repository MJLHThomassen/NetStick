/** Error with a message that can be shown to the user. */
export class HttpError extends Error {
  readonly status: number;
  /** More fields for the answer. */
  readonly details: object;
  constructor(status: number, message: string, details: object = {}) {
    super(message);
    this.status = status;
    this.details = details;
  }
}
