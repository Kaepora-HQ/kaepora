// A song's note: the model a song shows where the game holds it up, lays it down or stands it on a shelf. The game
// shows every song as the green rupee and holds no model of a note, so the note is a model of our own, written into a
// copy of the rupee's model file.
#pragma once

#include "byml.h"
#include "sarc.h"

#include <string>
#include <string_view>

constexpr std::string_view RupeeModel = "Model/Obj_Rupee.Obj_Rupee.bfres.zs";

bool IsSong(std::string_view actor);

// The note's file: the rupee's model under the song's name, which the engine finds a model by.
std::string NotePath(std::string_view song);

// The rupee's model, decompressed, with the song's note in place of the rupee, in the song's color. The file keeps its
// size and layout. The note takes the rupee's place in the model's memory pool, and only the shape's counts, sizes and
// bounds, the place its vertices start in the pool, and its material's color change.
std::string NoteModel(std::string_view rupee, std::string_view song);

// The member of an actor's pack that names its model, where the actor has a model info of its own.
std::string ModelInfoPath(std::string_view actor);

// The song's pack, its model the note.
void ShowNote(sarc::Files& songPack, std::string_view song);

// The song's ActorInfo row, its model the note and its bounds the note's, from the rupee's model, decompressed.
void ShowNote(byml::Node& songRow, std::string_view song, std::string_view rupee);
