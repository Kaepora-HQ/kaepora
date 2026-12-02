import { BunServices } from "@effect/platform-bun";
import { describe, expect, it } from "@voila.dev/effect-bun-test";
import { Effect, FileSystem, Formatter, String as Str, Stream } from "effect";
import { ChildProcess, ChildProcessSpawner } from "effect/process";
import { packageRoot } from "../src/scripts/runner.ts";

/**
 * A process that writes 600,000 of `letter`, as large as a machine's names, to `names.d.ts` in `folder` 100 times
 * through writeWhole, and fails at the first write that fails.
 */
const writer = (folder: string, letter: string) =>
	ChildProcess.make(
		process.execPath,
		[
			"-e",
			`import { BunFileSystem } from "@effect/platform-bun";
import { Effect, FileSystem } from "effect";
import { writeWhole } from ${Formatter.formatJson(`${packageRoot}/src/files.ts`)};
const text = ${Formatter.formatJson(letter)}.repeat(600_000);
await Effect.runPromise(Effect.gen(function* () {
	const fs = yield* FileSystem.FileSystem;
	for (let n = 0; n < 100; n += 1) {
		yield* writeWhole(fs, ${Formatter.formatJson(folder)}, "names.d.ts", text);
	}
}).pipe(Effect.provide(BunFileSystem.layer)));`,
		],
		{ cwd: packageRoot }
	);

describe("a whole file", () => {
	it.live(
		"two processes that write one file at once both succeed, and leave it whole",
		() =>
			Effect.gen(function* () {
				const fs = yield* FileSystem.FileSystem;
				const spawner = yield* ChildProcessSpawner.ChildProcessSpawner;
				const folder = yield* fs.makeTempDirectoryScoped();
				const ended = yield* Effect.forEach(
					["a", "b"],
					(letter) =>
						Effect.gen(function* () {
							const child = yield* spawner.spawn(writer(folder, letter));
							const [stderr, status] = yield* Effect.all(
								[
									Stream.mkString(Stream.decodeText(child.stderr)),
									child.exitStatus,
								],
								{ concurrency: "unbounded" }
							);
							return { status, stderr };
						}),
					{ concurrency: "unbounded" }
				);
				expect(ended).toEqual([
					{
						status: { _tag: "Exited", code: ChildProcessSpawner.ExitCode(0) },
						stderr: "",
					},
					{
						status: { _tag: "Exited", code: ChildProcessSpawner.ExitCode(0) },
						stderr: "",
					},
				]);
				expect([Str.repeat("a", 600_000), Str.repeat("b", 600_000)]).toContain(
					yield* fs.readFileString(`${folder}/names.d.ts`)
				);
				expect(yield* fs.readDirectory(folder)).toEqual(["names.d.ts"]);
			}).pipe(Effect.scoped, Effect.provide(BunServices.layer)),
		{ timeout: 60_000 }
	);
});
