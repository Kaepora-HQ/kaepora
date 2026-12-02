import { BunFileSystem } from "@effect/platform-bun";
import { describe, expect, it } from "@voila.dev/effect-bun-test";
import {
	ConfigProvider,
	Deferred,
	Effect,
	Fiber,
	FileSystem,
	Layer,
	String as Str,
} from "effect";
import { UserDirectories } from "effect/persistence";
import type { Step } from "../src/contract/record.ts";
import { StartState } from "../src/contract/state.ts";
import type { RunId } from "../src/contract/values.ts";
import { newRunId, SessionId } from "../src/contract/values.ts";
import { Runs } from "../src/host/runs.ts";

const heldNote = "a step whose write is held";

const step: Step = {
	at: Temporal.Instant.fromEpochMilliseconds(0),
	command: "note",
	input: heldNote,
	result: { _tag: "ok" },
	milliseconds: 0,
};

const header = (id: RunId) => ({
	id,
	session: SessionId.make("a-session"),
	machine: "a-machine",
	emulator: { program: "lichii" },
	game: "5eed",
	state: StartState.make({ base: "new-game-autosave" }),
});

/**
 * `body` with Runs, and a run's name, on this machine's files under a folder of the test's own, where each record's
 * text goes through `before` as it is written.
 */
const withRun = <A, E>(
	body: (runs: Runs["Service"], run: RunId) => Effect.Effect<A, E>,
	before: (text: string) => Effect.Effect<void> = () => Effect.void
) =>
	Effect.gen(function* () {
		const fs = yield* FileSystem.FileSystem;
		const folder = yield* fs.makeTempDirectoryScoped();
		const run = yield* newRunId;
		return yield* Effect.gen(function* () {
			const runs = yield* Runs;
			return yield* body(runs, run);
		}).pipe(
			Effect.provide(
				Runs.layer.pipe(
					Layer.provide([
						Layer.succeed(
							FileSystem.FileSystem,
							FileSystem.FileSystem.of({
								...fs,
								writeFileString: (path, text, options) =>
									Effect.andThen(
										before(text),
										fs.writeFileString(path, text, options)
									),
							})
						),
						UserDirectories.layer,
						ConfigProvider.layer(
							ConfigProvider.fromUnknown({ XDG_STATE_HOME: folder })
						),
					])
				)
			)
		);
	}).pipe(Effect.scoped, Effect.provide(BunFileSystem.layer));

describe("a run's record", () => {
	it.live(
		"a step whose fiber is interrupted while its record is written is in the record, on disk and in memory",
		() =>
			Effect.gen(function* () {
				const writing = yield* Deferred.make<void>();
				const held = yield* Deferred.make<void>();
				yield* withRun(
					(runs, run) =>
						Effect.gen(function* () {
							yield* Effect.scoped(
								Effect.gen(function* () {
									const recorder = yield* runs.begin(header(run));
									const stepping = yield* Effect.forkChild(recorder.step(step));
									yield* Deferred.await(writing);
									const interrupting = yield* Effect.forkChild(
										Fiber.interrupt(stepping)
									);
									yield* Deferred.succeed(held, undefined);
									yield* Fiber.join(interrupting);
									expect((yield* runs.get(run)).steps).toEqual([step]);
									yield* recorder.end({ _tag: "unchecked" });
								})
							);
							const ended = yield* runs.get(run);
							expect(ended.steps).toEqual([step]);
							expect(ended.outcome).toEqual({ _tag: "unchecked" });
						}),
					(text) =>
						Str.includes(text, heldNote)
							? Effect.andThen(
									Deferred.succeed(writing, undefined),
									Deferred.await(held)
								)
							: Effect.void
				);
			})
	);

	it.live("a run's first end is its outcome", () =>
		withRun((runs, run) =>
			Effect.gen(function* () {
				yield* Effect.scoped(
					Effect.gen(function* () {
						const recorder = yield* runs.begin(header(run));
						yield* recorder.end({
							_tag: "stopped",
							reason: "stop_game ended it",
						});
						yield* recorder.end({ _tag: "passed" }, "a result");
					})
				);
				const ended = yield* runs.get(run);
				expect(ended.outcome).toEqual({
					_tag: "stopped",
					reason: "stop_game ended it",
				});
				expect(ended.result).toBeUndefined();
			})
		)
	);
});
