import type { FileSystem } from "effect";
import { Effect } from "effect";

/**
 * Writes `text` to the file `name` in `folder` through a scratch file of its own there, renamed over the file: a reader
 * only ever sees a whole file, and two writers of one file at once never share a scratch file.
 */
export const writeWhole = (
	fs: FileSystem.FileSystem,
	folder: string,
	name: string,
	text: string
) =>
	Effect.scoped(
		Effect.gen(function* () {
			const scratch = yield* fs.makeTempFileScoped({ directory: folder });
			yield* fs.writeFileString(scratch, text);
			yield* fs.rename(scratch, `${folder}/${name}`);
		})
	);
