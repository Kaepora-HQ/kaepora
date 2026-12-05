/** Opens the chest before Link, `IsTreasureBoxOpen.5005` by its hash, under a limit of three seconds. */
import { Effect } from "effect";
import { script } from "../../src/script.ts";

export default script({
	about: "A script with a limit of three seconds.",
	limit: "3 seconds",
	state: { base: "test-base" },
	run: (game) =>
		game.press("A").pipe(Effect.andThen(game.check("0x1d2a8fff", true))),
});
