/**
 * The test clock, as the fakes' code sleeps on it. Under the watch's layer each sleep is noted with the duration it
 * asked for, which is the very value the code keeps as that timer, and a Supervisor says when its fiber starts it. So a
 * step of the clock names the timer it ends, waits for the code to sleep it, and moves the clock to its end, not
 * through real time. Every fake of a test shares the one watch of the test's clock.
 *
 * A connection's pings count on this clock too, and their answers come back over a real socket. The clock wakes the
 * next sleep only after the fiber it woke last has run and the clock has yielded to the event loop, so two turns of it
 * or more pass between one ping and the next, and an answer is read within one. Measured over 3,873 pings of the lease
 * and idle tests in eight runs, five of them on one core shared with eight busy loops: every answer was read before
 * the next ping.
 */
import type { Duration, Fiber } from "effect";
import {
	Array as Arr,
	Clock,
	Effect,
	Latch,
	Layer,
	Option,
	PubSub,
	Semaphore,
	Supervisor,
} from "effect";
import type { TestClock } from "effect/testing";

export interface ClockWatch {
	/** The test clock, noting each sleep of the fibers forked under it. */
	readonly layer: Layer.Layer<never>;
	/** Waits until a noted fiber sleeps `timer`, the code's own value for it, and moves the clock to that sleep's end. */
	readonly passes: (timer: Duration.Duration) => Effect.Effect<void>;
	/** Waits until a noted fiber sleeps `timer`, the code's own value for it. */
	readonly sleeps: (timer: Duration.Duration) => Effect.Effect<void>;
}

/** Each watch, by the test clock and by the noting clock its layer gives, so a fake made under the layer finds it. */
const watches = new WeakMap<Clock.Clock, ClockWatch>();

const watchOf = Effect.fnUntraced(function* (clock: TestClock.TestClock) {
	const changes = yield* PubSub.unbounded<void>();
	const changed = () => {
		PubSub.publishUnsafe(changes, undefined);
	};
	/** The duration each fiber's latest sleep asked for. */
	const asked = new WeakMap<Fiber.Fiber<unknown, unknown>, Duration.Duration>();
	/** The duration each sleep asked for, by the latch its fiber waits on. */
	const timers = new WeakMap<Latch.Latch, Duration.Duration>();
	const noting: Clock.Clock = {
		...clock,
		sleep: (duration) =>
			Effect.withFiber((fiber) => {
				asked.set(fiber, duration);
				return clock.sleep(duration);
			}),
	};
	/** When a fiber sleeps `timer`, the time it wakes. */
	const wakesAfter = (timer: Duration.Duration) =>
		Arr.findFirst(
			clock.stateUnsafe().sleeps,
			([, latch]) => timers.get(latch) === timer
		).pipe(Option.map(([at]) => at));
	const sleepsUntil = (timer: Duration.Duration) =>
		Effect.scoped(
			Effect.gen(function* () {
				const each = yield* PubSub.subscribe(changes);
				let wakes = wakesAfter(timer);
				while (Option.isNone(wakes)) {
					yield* PubSub.take(each);
					wakes = wakesAfter(timer);
				}
				return wakes.value;
			})
		);
	// One move at a time, each to a time not yet passed, so two never add up past where either was going.
	const moving = Semaphore.makeUnsafe(1);
	const watch: ClockWatch = {
		layer: Layer.mergeAll(
			Layer.succeed(Clock.Clock, noting),
			Supervisor.layer({
				onStart: () => undefined,
				onEnd: () => undefined,
				// A sleep's fiber blocks on its latch as it starts the sleep.
				onBlock: (fiber, on) => {
					const timer = asked.get(fiber);
					if (Latch.isLatch(on) && timer !== undefined) {
						timers.set(on, timer);
						queueMicrotask(changed);
					}
				},
				onUnblock: () => undefined,
			})
		),
		passes: (timer) =>
			Effect.flatMap(sleepsUntil(timer), (wakes) =>
				moving.withPermits(1)(
					Effect.suspend(() => {
						const left = wakes - clock.currentTimeMillisUnsafe();
						return left > 0 ? clock.adjust(left) : Effect.void;
					})
				)
			),
		sleeps: (timer) => Effect.asVoid(sleepsUntil(timer)),
	};
	watches.set(clock, watch);
	watches.set(noting, watch);
	return watch;
});

/** A test that keeps the live clock has nothing to watch: its fakes' sleeps take real time. */
const unwatched: ClockWatch = {
	layer: Layer.empty,
	passes: () => Effect.never,
	sleeps: () => Effect.never,
};

const isTestClock = (clock: Clock.Clock): clock is TestClock.TestClock =>
	"stateUnsafe" in clock;
/** The watch of the test's clock, made by the first fake that asks for it. */
export const clockWatch: Effect.Effect<ClockWatch> = Effect.withFiber(
	(fiber) => {
		const clock = fiber.getRef(Clock.Clock);
		if (!isTestClock(clock)) {
			return Effect.succeed(unwatched);
		}
		const kept = watches.get(clock);
		return kept === undefined ? watchOf(clock) : Effect.succeed(kept);
	}
);
