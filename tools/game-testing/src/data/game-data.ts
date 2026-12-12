/**
 * A saved value is named by every string in the game's files whose murmur3 is the value's hash, and by its struct:
 * the member of struct S named M is the value `S.M`, checked against both hashes the list gives. A name only a string
 * gives can be chance; a struct member's cannot.
 */
import { SqliteClient } from "@effect/sql-sqlite-bun";
import {
	Array as Arr,
	Config,
	Context,
	Effect,
	FileSystem,
	Layer,
	Option,
	Order,
	Schema,
	String as Str,
} from "effect";
import { UserDirectories } from "effect/persistence";
import { ChildProcessSpawner } from "effect/process";
import { SqlClient, SqlSchema } from "effect/sql";
import type { ValueType as ValueTypeSchema } from "../contract/plan.ts";
import type { UnmeasuredFile } from "../contract/record.ts";
import type { NameMatch } from "../contract/rpc.ts";
import type { Mod } from "../contract/state.ts";
import type {
	NameKind,
	Position,
	Saved,
	TableKind,
} from "../contract/values.ts";
import type { DumpFailed } from "../errors.ts";
import {
	ModUnreadable,
	NoGameHere,
	StateRefused,
	UnknownName,
} from "../errors.ts";
import type { Dump } from "./build.ts";
import {
	ChoicesJson,
	fill,
	listed,
	makeDump,
	PouchRowJson,
	readGame,
	SavedJson,
	saveFiles,
	scalarGroups,
} from "./build.ts";
import type { PouchRow } from "./dump.ts";
import { FileLine, GameDataList, Key, ModLine, modTooLarge } from "./dump.ts";

/** The layout of the cache file; a change to its tables raises it, which gives every game file a new cache. */
const cacheLayout = 2;

export type ValueType = typeof ValueTypeSchema.Type;

export type SaveFileName = (typeof saveFiles)[number] | "none";

export interface GameValue {
	readonly choices: readonly string[];
	/** The game data list's `DefaultValue`. */
	readonly default: Saved;
	readonly file: SaveFileName;
	readonly hash: number;
	readonly name: string;
	/** Whether the game's files give the value this name, so a record built from a placement is that record. */
	readonly named: boolean;
	readonly type: ValueType;
}

/**
 * A value a mod's new game starts with in place of the game's own start, `value.default`; or, `added`, a value the mod
 * adds to the game's list, which no base holds, named by its hash, with the mod's entry as its `value`.
 */
export interface StartValue {
	readonly added: boolean;
	readonly to: Saved;
	readonly value: GameValue;
}

export interface Item {
	readonly name: string;
	readonly row: PouchRow;
	/** The actor the save records it under, `ActorInfo.ActorName`. */
	readonly savedActor: string;
}

export interface Scene {
	readonly dungeon: string;
	readonly folder: string;
	readonly name: string;
	readonly outdoors: boolean;
	readonly rooms: number;
}

export type Point = typeof Position.Type;

export interface Landing {
	readonly name: string;
	readonly position: Point;
	readonly scene: string;
	/** Radians about the vertical axis: 0 faces +Z, a quarter turn faces +X. */
	readonly yaw: number;
}

export interface Placement {
	readonly actor: string;
	readonly hash: string;
	/** An anchor's or a named actor's own name. */
	readonly name: string | undefined;
	readonly position: Point;
	readonly room: number | undefined;
	readonly scene: string;
	readonly yaw: number;
}

export type PlacementQuery =
	| { readonly scene: string; readonly room?: number }
	| { readonly hash: string }
	| { readonly actor: string };

export class GameData extends Context.Service<
	GameData,
	{
		readonly key: string;
		readonly value: (name: string) => Effect.Effect<GameValue, UnknownName>;
		readonly find: (name: string) => Effect.Effect<Option.Option<GameValue>>;
		readonly item: (name: string) => Effect.Effect<Item, UnknownName>;
		readonly items: readonly Item[];
		readonly scene: (name: string) => Option.Option<Scene>;
		readonly landing: (name: string) => Option.Option<Landing>;
		readonly placements: (
			query: PlacementQuery
		) => Effect.Effect<readonly Placement[]>;
		readonly isKey: (key: bigint) => Effect.Effect<boolean>;
		readonly named: (
			placements: readonly Placement[],
			flows: readonly string[]
		) => Effect.Effect<readonly string[]>;
		readonly names: (kind: TableKind) => Effect.Effect<readonly string[]>;
		readonly checkMod: (
			folder: string
		) => Effect.Effect<readonly UnmeasuredFile[], StateRefused | DumpFailed>;
		/** Each value the mod's game data list starts a new game with that the game's own list starts otherwise. */
		readonly startValues: (
			mod: Mod
		) => Effect.Effect<readonly StartValue[], ModUnreadable>;
		readonly search: (
			text: string,
			options: { readonly kind?: NameKind; readonly limit: number }
		) => Effect.Effect<readonly NameMatch[]>;
	}
>()("game-testing/data/game-data/GameData") {
	/** The game's tables from this machine's cache of them, which a game file not cached yet fills first. */
	static readonly layer = Layer.unwrap(
		Effect.gen(function* () {
			const fs = yield* FileSystem.FileSystem;
			const spawner = yield* ChildProcessSpawner.ChildProcessSpawner;
			const game = yield* Config.String("GAME_TESTING_GAME_FILE").pipe(
				Effect.catchTag("ConfigError", () => NoGameHere.make({}))
			);
			const program = yield* Config.String("GAME_TESTING_PATCHER").pipe(
				Effect.orDie
			);
			if (!(yield* fs.exists(game).pipe(Effect.orDie))) {
				return yield* NoGameHere.make({ path: game });
			}
			const dump = makeDump(spawner, program, game);
			const printed = yield* dump.run("key");
			const key = yield* dump.decode(Key, printed);
			const name = `${key.key}-${key.build}-${key.format}-${cacheLayout}`;
			const directories = yield* UserDirectories.UserDirectories;
			const cache = yield* directories.cache("game-testing").pipe(Effect.orDie);
			const folder = `${cache}/game-data`;
			const path = `${folder}/${name}.sqlite`;
			if (!(yield* fs.exists(path).pipe(Effect.orDie))) {
				yield* fs.makeDirectory(folder, { recursive: true }).pipe(Effect.orDie);
				const read = yield* readGame(dump);
				yield* Effect.scoped(
					Effect.gen(function* () {
						const building = yield* fs
							.makeTempDirectoryScoped({ directory: folder })
							.pipe(Effect.orDie);
						yield* fill(`${building}/${name}.sqlite`, read);
						yield* fs
							.rename(`${building}/${name}.sqlite`, path)
							.pipe(Effect.orDie);
					})
				);
			}
			return Layer.effect(GameData, serve(name, dump, fs)).pipe(
				Layer.provide(
					Layer.orDie(SqliteClient.layer({ filename: path, readonly: true }))
				)
			);
		})
	);
}

const ValueRow = Schema.Struct({
	name: Schema.NullOr(Schema.String),
	type: Schema.Literals(scalarGroups),
	default: SavedJson,
	file: Schema.Literals([...saveFiles, "none"]),
	choices: ChoicesJson,
});
const ItemRow = Schema.Struct({
	name: Schema.String,
	savedActor: Schema.String,
	row: PouchRowJson,
});
const SceneRow = Schema.Struct({
	name: Schema.String,
	folder: Schema.String,
	dungeon: Schema.String,
	rooms: Schema.Int,
	outdoors: Schema.Literals([0, 1]),
});
const PlaceRow = Schema.Struct({
	name: Schema.String,
	scene: Schema.String,
	x: Schema.Finite,
	y: Schema.Finite,
	z: Schema.Finite,
	yaw: Schema.Finite,
});
const PlacementRow = Schema.Struct({
	hash: Schema.String,
	scene: Schema.String,
	actor: Schema.String,
	name: Schema.NullOr(Schema.String),
	room: Schema.NullOr(Schema.Int),
	x: Schema.Finite,
	y: Schema.Finite,
	z: Schema.Finite,
	yaw: Schema.Finite,
});
const Text = Schema.Struct({ text: Schema.String });
const NameRow = Schema.Struct({
	kind: Schema.String,
	name: Schema.String,
	about: Schema.String,
});

/** Where a mod carries its game data list, whose defaults are what its new game starts with. */
const startList = "romfs/GameData/GameDataList.Product.110.byml.zs";

const DefaultRow = Schema.Struct({ hash: Schema.Int, text: Schema.String });

/** The placements a query asks for, as a condition on the placement table. */
const placementWhere = (sql: SqlClient.SqlClient, query: PlacementQuery) => {
	if ("hash" in query) {
		return sql`hash = ${query.hash}`;
	}
	if ("actor" in query) {
		return sql`actor = ${query.actor}`;
	}
	return query.room === undefined
		? sql`scene = ${query.scene}`
		: sql`scene = ${query.scene} AND room = ${query.room}`;
};

const placementOf = (row: typeof PlacementRow.Type): Placement => ({
	hash: row.hash,
	scene: row.scene,
	actor: row.actor,
	name: row.name ?? undefined,
	room: row.room ?? undefined,
	position: [row.x, row.y, row.z],
	yaw: row.yaw,
});

// The cache is this machine's own, built by this code, so a query it refuses or a row that does not decode is a defect.
const serve = Effect.fn("GameData.open")(function* (
	key: string,
	dump: Dump,
	fs: FileSystem.FileSystem
) {
	const sql = yield* SqlClient.SqlClient;
	const texts = Schema.decodeUnknownEffect(Schema.Array(Text));
	const valueByHash = SqlSchema.findOneOption({
		Request: Schema.Int,
		Result: ValueRow,
		execute: (hash) =>
			sql`SELECT name, type, default_value AS "default", file, choices FROM value WHERE hash = ${hash}`,
	});

	const items =
		yield* sql`SELECT name, saved AS "savedActor", row FROM item`.pipe(
			Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(ItemRow))),
			Effect.orDie
		);
	const scenes = yield* sql`SELECT * FROM scene`.pipe(
		Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(SceneRow))),
		Effect.orDie
	);
	const landings = yield* sql`SELECT * FROM landing`.pipe(
		Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(PlaceRow))),
		Effect.orDie
	);
	const itemsByName = new Map(Arr.map(items, (item) => [item.name, item]));
	const scenesByName = new Map(
		Arr.map(scenes, (scene): [string, Scene] => [
			scene.name,
			{ ...scene, outdoors: scene.outdoors === 1 },
		])
	);
	const landingsByName = new Map(
		Arr.map(landings, (landing): [string, Landing] => [
			landing.name,
			{
				name: landing.name,
				scene: landing.scene,
				position: [landing.x, landing.y, landing.z],
				yaw: landing.yaw,
			},
		])
	);
	const names = (kind: TableKind) =>
		sql`SELECT name AS text FROM name WHERE kind = ${kind}`.pipe(
			Effect.flatMap(texts),
			Effect.map(Arr.map((row) => row.text)),
			Effect.orDie
		);
	const unknown = (kind: TableKind, asked: string) =>
		Effect.flatMap(names(kind), (known) =>
			UnknownName.make({ kind, asked, suggestions: nearest(asked, known) })
		);

	const gameValue = (
		name: string,
		hash: number,
		found: typeof ValueRow.Type
	): GameValue => ({
		name,
		named: found.name === name,
		hash,
		type: found.type,
		default: found.default,
		file: found.file,
		choices: found.choices,
	});

	const find = Effect.fn("GameData.find")(function* (name: string) {
		const hash = valueHash(name);
		const row = yield* valueByHash(hash);
		const raw = Str.startsWith(name, "0x");
		// A name whose hash the game's files give to another name is a chance match, not this value.
		return Option.map(
			Option.filter(
				row,
				(found) => raw || found.name === null || found.name === name
			),
			(found) => gameValue(name, hash, found)
		);
	}, Effect.orDie);

	/** The game's own start of every value, as the cache writes it, so two starts compare as text. */
	const ownStarts = yield* Effect.cached(
		sql`SELECT hash, default_value AS text FROM value`.pipe(
			Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(DefaultRow))),
			Effect.map((all) => new Map(Arr.map(all, (row) => [row.hash, row.text]))),
			Effect.orDie
		)
	);
	const startValues = Effect.fn("GameData.startValues")(function* (mod: Mod) {
		const carried = Arr.findFirst(mod.files, (file) => file.path === startList);
		if (Option.isNone(carried)) {
			return [];
		}
		const where = `${mod.name}/${startList}`;
		const unreadable = (detail: string) =>
			ModUnreadable.make({ folder: where, reason: "list", detail });
		const printed = yield* Effect.scoped(
			Effect.gen(function* () {
				const folder = yield* Effect.orDie(fs.makeTempDirectoryScoped());
				// The dump opens a file by its name's ending, as the game does.
				const file = `${folder}/${Arr.lastNonEmpty(Str.split(startList, "/"))}`;
				yield* Effect.orDie(fs.writeFile(file, carried.value.bytes));
				return yield* dump
					.run("open", file)
					.pipe(
						Effect.catchTag("DumpFailed", (failed) =>
							unreadable(Str.trim(Str.replaceAll(failed.stderr, file, where)))
						)
					);
			})
		);
		const { root } = yield* dump.decode(FileLine, printed);
		const list = yield* Schema.decodeUnknownEffect(GameDataList)(root).pipe(
			Effect.mapError((issue) => unreadable(issue.message))
		);
		const own = yield* ownStarts;
		const changed = yield* Effect.filter(
			listed(list),
			(entry) =>
				Effect.map(
					Effect.orDie(Schema.encodeEffect(SavedJson)(entry.default)),
					(text) => own.get(entry.hash) !== text
				),
			{ concurrency: 1 }
		);
		return yield* Effect.forEach(
			changed,
			Effect.fnUntraced(function* (entry): Effect.fn.Return<
				StartValue,
				ModUnreadable
			> {
				const found = yield* Effect.orDie(valueByHash(entry.hash));
				const hex = `0x${entry.hash.toString(16)}`;
				if (Option.isNone(found)) {
					return {
						added: true,
						value: { ...entry, name: hex, named: false },
						to: entry.default,
					};
				}
				return {
					added: false,
					value: gameValue(found.value.name ?? hex, entry.hash, found.value),
					to: entry.default,
				};
			}),
			{ concurrency: 1 }
		);
	});

	return GameData.of({
		key,
		find,
		value: (name) =>
			Effect.flatMap(find(name), (found) =>
				Option.isSome(found)
					? Effect.succeed(found.value)
					: unknown("value", name)
			),
		item: (name) => {
			const item = itemsByName.get(name);
			return item === undefined ? unknown("item", name) : Effect.succeed(item);
		},
		items,
		scene: (name) => Option.fromNullishOr(scenesByName.get(name)),
		landing: (name) => Option.fromNullishOr(landingsByName.get(name)),
		placements: (query) =>
			sql`SELECT * FROM placement WHERE ${placementWhere(sql, query)}`.pipe(
				Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(PlacementRow))),
				Effect.map(Arr.map(placementOf)),
				Effect.orDie
			),
		isKey: (actorKey) =>
			sql`SELECT key FROM actor_key WHERE key = ${actorKey.toString()}`.pipe(
				Effect.map(Arr.isReadonlyArrayNonEmpty),
				Effect.orDie
			),
		named: Effect.fn("GameData.named")(function* (placements, flows) {
			const bound =
				yield* sql`SELECT DISTINCT module AS text FROM binding WHERE actor IN ${sql.in(Arr.map(placements, (placement) => placement.hash))}`.pipe(
					Effect.flatMap(texts)
				);
			const modules = new Set(Arr.map(bound, (row) => row.text));
			const pending = [...modules];
			for (
				let module = pending.pop();
				module !== undefined;
				module = pending.pop()
			) {
				const children =
					yield* sql`SELECT child AS text FROM module_child WHERE module = ${module}`.pipe(
						Effect.flatMap(texts)
					);
				for (const { text: child } of children) {
					if (!modules.has(child)) {
						modules.add(child);
						pending.push(child);
					}
				}
			}
			const sources = Arr.dedupe([
				...Arr.map(placements, (placement) => placement.actor),
				...flows,
			]);
			const named =
				yield* sql`SELECT DISTINCT name AS text FROM named WHERE (kind = 'module' AND source IN ${sql.in([...modules])}) OR (kind = 'flow' AND source IN ${sql.in(sources)}) ORDER BY name`.pipe(
					Effect.flatMap(texts)
				);
			return Arr.map(named, (row) => row.text);
		}, Effect.orDie),
		names,
		checkMod: Effect.fn("GameData.checkMod")(function* (folder) {
			const done = yield* dump.exec("check-mod", [folder], [0, modTooLarge]);
			const lines = yield* Effect.forEach(
				dump.lines(done.stdout),
				(line) => dump.decode(ModLine, line),
				{ concurrency: 1 }
			);
			if (done.exitCode === modTooLarge) {
				return yield* StateRefused.make({
					reason: "mod-too-large",
					detail: Arr.join(
						Arr.flatMapNullishOr(lines, (line) =>
							"needs" in line
								? `${line.path} needs ${line.needs} bytes in the size table, which gives it ${line.entry}.`
								: undefined
						),
						" "
					),
				});
			}
			return Arr.flatMapNullishOr(lines, (line) =>
				"unchecked" in line
					? { path: line.path, reason: line.unchecked }
					: undefined
			);
		}),
		startValues,
		search: (text, options) => {
			const kind = options.kind ?? null;
			const like = `%${text}%`;
			// An event setting is named by the saved value that says it was played, HavePlayedEvent.<setting>.
			return sql`SELECT kind, name, about FROM (SELECT kind, name, about FROM name WHERE (${kind} IS NULL OR kind = ${kind}) AND (name LIKE ${like} OR about LIKE ${like}) UNION ALL SELECT 'event' AS kind, substr(name, 17) AS name, about FROM name WHERE (${kind} IS NULL OR ${kind} = 'event') AND kind = 'value' AND name LIKE 'HavePlayedEvent.%' AND substr(name, 17) LIKE ${like}) ORDER BY length(name), name LIMIT ${options.limit}`.pipe(
				Effect.flatMap(Schema.decodeUnknownEffect(Schema.Array(NameRow))),
				Effect.orDie
			);
		},
	});
});

/** A saved value's hash: its name's murmur3, or `0x` and the hash itself. */
export const valueHash = (name: string) =>
	Str.startsWith(name, "0x")
		? Number.parseInt(name, 16)
		: Bun.hash.murmur32v3(name);

const editDistance = (a: string, b: string) => {
	let previous = Arr.range(0, b.length);
	for (const [i, left] of [...a].entries()) {
		const current = [i + 1];
		for (const [j, right] of [...b].entries()) {
			current.push(
				Math.min(
					(previous[j + 1] as number) + 1,
					(current[j] as number) + 1,
					(previous[j] as number) + (left === right ? 0 : 1)
				)
			);
		}
		previous = current as Arr.NonEmptyArray<number>;
	}
	return previous[b.length] as number;
};

export const nearest = (asked: string, names: readonly string[]) =>
	Arr.map(
		Arr.take(
			Arr.sort(
				Arr.map(names, (name) => ({ name, far: editDistance(asked, name) })),
				Order.mapInput(
					Order.Number,
					(near: { readonly far: number }) => near.far
				)
			),
			5
		),
		(near) => near.name
	);
