/** The SHA-256 of a file's bytes or a text, as hex, as the tables, a run's record and the contract name them. */
export const sha256 = (input: Uint8Array | string) =>
	new Bun.CryptoHasher("sha256").update(input).digest("hex");
