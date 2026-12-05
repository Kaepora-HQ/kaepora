/** Prints a line of its own on stdout, where its child says its events, then opens the chest. */
import { Console, Effect } from "effect";
import { script } from "../../src/script.ts";

export default script({
	about: "A line a script prints is not an event of its run.",
	state: { base: "test-base" },
	run: (game) =>
		Effect.gen(function* () {
			yield* Console.log("a line of the script's own");
			yield* game.press("A");
			return yield* game.check("0x1d2a8fff", true);
		}),
});
