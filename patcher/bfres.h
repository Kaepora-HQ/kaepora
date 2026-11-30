// The layout of a model file, BFRES version 10, that more than one of the patcher's readers takes.
#pragma once

#include <cstddef>

// Where the file holds the offset of its one model.
constexpr size_t FresModel = 0x28;
constexpr size_t FmdlSkeleton = 0x18;
constexpr size_t SkeletonBones = 0x10;
constexpr size_t BoneSize = 0x58;
constexpr size_t BoneTranslate = 0x4C;
