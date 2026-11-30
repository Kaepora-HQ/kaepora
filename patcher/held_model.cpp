#include "held_model.h"

#include "bfres.h"
#include "bytes.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <iterator>
#include <map>
#include <optional>
#include <stdexcept>

namespace {

constexpr size_t SkeletonFlags = 0x04;
constexpr size_t SkeletonBoneCount = 0x38;
constexpr uint32_t EulerRotation = 0x1000;
constexpr size_t BoneName = 0x00;
constexpr size_t BoneParent = 0x22;
constexpr size_t BoneFlags = 0x2C;
constexpr size_t BoneScale = 0x30;
constexpr size_t BoneRotate = 0x3C;
// The bone undoes its parent's scale before its own rotation and scale.
constexpr uint32_t SegmentScaleCompensate = 1u << 23;
constexpr uint32_t ScaleUniform = 1u << 24;
constexpr uint32_t ScaleVolumeOne = 1u << 25;
constexpr uint32_t RotateZero = 1u << 26;
constexpr uint32_t TranslateZero = 1u << 27;
constexpr uint32_t ValueFlags = ScaleUniform | ScaleVolumeOne | RotateZero | TranslateZero;

constexpr size_t FresSkeletalAnimations = 0x58;
constexpr size_t FresSkeletalAnimationDictionary = 0x60;
constexpr size_t DictionaryCount = 0x04;
constexpr size_t AnimationSize = 0x50;
constexpr size_t AnimationName = 0x08;
constexpr size_t AnimationBones = 0x28;
constexpr size_t AnimationBoneCount = 0x4C;
constexpr size_t BoneAnimationSize = 0x38;
constexpr size_t BoneAnimationName = 0x00;
constexpr size_t BoneAnimationBase = 0x10;
constexpr size_t BoneAnimationFlags = 0x28;
constexpr size_t BoneAnimationCurveCount = 0x2E;
constexpr uint32_t HoldsScale = 0x08;
constexpr uint32_t HoldsRotate = 0x10;
constexpr uint32_t HoldsTranslate = 0x20;

constexpr std::string_view SklRoot = "Skl_Root";

using Vec3 = std::array<float, 3>;

// A bone's place in its parent's space: its scale, its rotation about X, then Y, then Z in radians, its translation.
struct Transform {
    Vec3 scale;
    Vec3 rotation;
    Vec3 translation;
};

struct Bone {
    std::string_view name;
    int16_t parent;
    uint32_t flags;
    Transform rest;
    size_t at;
};

struct PoseBone {
    std::optional<Vec3> scale;
    std::optional<Vec3> rotation;
    std::optional<Vec3> translation;
};
using Pose = std::map<std::string_view, PoseBone, std::less<>>;

using Matrix = std::array<std::array<double, 4>, 3>;

Vec3 Rotation(std::string_view data, size_t at) {
    const auto [x, y, z, w] = ReadAt<std::array<float, 4>>(data, at);
    return { x, y, z };
}

std::vector<Bone> Bones(std::string_view model) {
    const uint64_t skeleton = ReadAt<uint64_t>(model, ReadAt<uint64_t>(model, FresModel) + FmdlSkeleton);
    if ((ReadAt<uint32_t>(model, skeleton + SkeletonFlags) & EulerRotation) == 0) {
        throw std::runtime_error("the skeleton's rotations are not Euler angles");
    }
    const uint64_t first = ReadAt<uint64_t>(model, skeleton + SkeletonBones);
    std::vector<Bone> bones;
    for (uint16_t i = 0, count = ReadAt<uint16_t>(model, skeleton + SkeletonBoneCount); i < count; ++i) {
        const size_t at = first + size_t(i) * BoneSize;
        const auto parent = ReadAt<int16_t>(model, at + BoneParent);
        if (parent >= int(i)) {
            throw std::runtime_error(std::format("bone {} comes before its parent", i));
        }
        bones.push_back({ .name = NameAt(model, at + BoneName),
                          .parent = parent,
                          .flags = ReadAt<uint32_t>(model, at + BoneFlags),
                          .rest = { .scale = ReadAt<Vec3>(model, at + BoneScale),
                                    .rotation = Rotation(model, at + BoneRotate),
                                    .translation = ReadAt<Vec3>(model, at + BoneTranslate) },
                          .at = at });
    }
    return bones;
}

size_t IndexOf(const std::vector<Bone>& bones, std::string_view name) {
    const auto bone = std::ranges::find(bones, name, &Bone::name);
    if (bone == bones.end()) {
        throw std::runtime_error(std::format("the model has no bone {}", name));
    }
    return size_t(bone - bones.begin());
}

Matrix Local(const Transform& transform, const Vec3& undo) {
    const auto [x, y, z] = transform.rotation;
    const double cx = std::cos(x), sx = std::sin(x), cy = std::cos(y), sy = std::sin(y), cz = std::cos(z),
                 sz = std::sin(z);
    const std::array<std::array<double, 3>, 3> rotation = { {
        { cy * cz, sx * sy * cz - cx * sz, cx * sy * cz + sx * sz },
        { cy * sz, sx * sy * sz + cx * cz, cx * sy * sz - sx * cz },
        { -sy, sx * cy, cx * cy },
    } };
    Matrix matrix;
    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < 3; ++j) {
            matrix[i][j] = rotation[i][j] * transform.scale[j] * undo[i];
        }
        matrix[i][3] = transform.translation[i];
    }
    return matrix;
}

Matrix Times(const Matrix& a, const Matrix& b) {
    Matrix product;
    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < 4; ++j) {
            product[i][j] = (j == 3 ? a[i][3] : 0) + a[i][0] * b[0][j] + a[i][1] * b[1][j] + a[i][2] * b[2][j];
        }
    }
    return product;
}

std::vector<Matrix> World(const std::vector<Bone>& bones, const std::vector<Transform>& transforms) {
    std::vector<Matrix> world;
    for (size_t i = 0; i < bones.size(); ++i) {
        const int16_t parent = bones[i].parent;
        Vec3 undo = { 1, 1, 1 };
        if (parent >= 0 && (bones[i].flags & SegmentScaleCompensate) != 0) {
            std::ranges::transform(transforms[size_t(parent)].scale, undo.begin(), [](float s) { return 1 / s; });
        }
        const Matrix local = Local(transforms[i], undo);
        world.push_back(parent < 0 ? local : Times(world[size_t(parent)], local));
    }
    return world;
}

Transform Decomposed(const Matrix& matrix) {
    Transform transform;
    std::array<std::array<double, 3>, 3> rotation;
    for (size_t j = 0; j < 3; ++j) {
        const double scale = std::hypot(matrix[0][j], matrix[1][j], matrix[2][j]);
        transform.scale[j] = float(scale);
        for (size_t i = 0; i < 3; ++i) {
            rotation[i][j] = matrix[i][j] / scale;
        }
        transform.translation[j] = float(matrix[j][3]);
    }
    transform.rotation = { float(std::atan2(rotation[2][1], rotation[2][2])),
                           float(std::asin(std::clamp(-rotation[2][0], -1.0, 1.0))),
                           float(std::atan2(rotation[1][0], rotation[0][0])) };
    const Matrix back = Local(transform, { 1, 1, 1 });
    for (size_t i = 0; i < 3; ++i) {
        for (size_t j = 0; j < 4; ++j) {
            if (std::abs(back[i][j] - matrix[i][j]) > 1e-4) {
                throw std::runtime_error("a bone's place in the pose is no scale, rotation and translation");
            }
        }
    }
    return transform;
}

std::optional<Pose> PoseOf(std::string_view animations, std::string_view name) {
    const uint64_t first = ReadAt<uint64_t>(animations, FresSkeletalAnimations);
    const uint64_t names = ReadAt<uint64_t>(animations, FresSkeletalAnimationDictionary);
    if (first == 0 || names == 0) {
        return std::nullopt;
    }
    for (uint32_t i = 0, count = ReadAt<uint32_t>(animations, names + DictionaryCount); i < count; ++i) {
        const size_t at = first + size_t(i) * AnimationSize;
        if (NameAt(animations, at + AnimationName) != name) {
            continue;
        }
        Pose pose;
        const uint64_t bones = ReadAt<uint64_t>(animations, at + AnimationBones);
        for (uint16_t b = 0, count = ReadAt<uint16_t>(animations, at + AnimationBoneCount); b < count; ++b) {
            const size_t bone = bones + size_t(b) * BoneAnimationSize;
            if (ReadAt<uint8_t>(animations, bone + BoneAnimationCurveCount) != 0) {
                throw std::runtime_error(std::format("{} moves in time", name));
            }
            const auto flags = ReadAt<uint32_t>(animations, bone + BoneAnimationFlags);
            size_t value = ReadAt<uint64_t>(animations, bone + BoneAnimationBase);
            PoseBone& values = pose[NameAt(animations, bone + BoneAnimationName)];
            if ((flags & HoldsScale) != 0) {
                values.scale = ReadAt<Vec3>(animations, value);
                value += sizeof(Vec3);
            }
            if ((flags & HoldsRotate) != 0) {
                values.rotation = Rotation(animations, value);
                value += sizeof(std::array<float, 4>);
            }
            if ((flags & HoldsTranslate) != 0) {
                values.translation = ReadAt<Vec3>(animations, value);
            }
        }
        return pose;
    }
    return std::nullopt;
}

Pose HoldUpPose(const std::vector<std::string>& animations) {
    for (const std::string_view name : { "Pose_GetDemo", "Pose_Common" }) {
        for (const std::string& file : animations) {
            if (std::optional<Pose> pose = PoseOf(file, name)) {
                return *pose;
            }
        }
    }
    throw std::runtime_error("the item has no hold-up pose");
}

// Each flag lets the engine skip work, so one left unset costs only time (inferred). Each is set only where it holds
// exactly, and the scale's volume flag only for a scale of one, the one value its meaning is sure for.
uint32_t FlagsOf(const Transform& transform) {
    const auto [x, y, z] = transform.scale;
    return (x == y && y == z ? ScaleUniform : 0) | (transform.scale == Vec3{ 1, 1, 1 } ? ScaleVolumeOne : 0) |
           (transform.rotation == Vec3{} ? RotateZero : 0) | (transform.translation == Vec3{} ? TranslateZero : 0);
}

} // namespace

std::array<float, 3> SklRootAtRest(std::string_view model) {
    const std::vector<Bone> bones = Bones(model);
    std::vector<Transform> rest;
    std::ranges::transform(bones, std::back_inserter(rest), &Bone::rest);
    const Matrix root = World(bones, rest)[IndexOf(bones, SklRoot)];
    return { float(root[0][3]), float(root[1][3]), float(root[2][3]) };
}

std::string HeldModel(std::string_view model, const std::vector<std::string>& animations) {
    const Pose pose = HoldUpPose(animations);
    const std::vector<Bone> bones = Bones(model);
    std::vector<Transform> posed;
    for (const Bone& bone : bones) {
        Transform transform = bone.rest;
        if (const auto values = pose.find(bone.name); values != pose.end()) {
            transform = { .scale = values->second.scale.value_or(transform.scale),
                          .rotation = values->second.rotation.value_or(transform.rotation),
                          .translation = values->second.translation.value_or(transform.translation) };
        }
        posed.push_back(transform);
    }
    const std::vector<Matrix> world = World(bones, posed);
    const size_t root = IndexOf(bones, SklRoot);
    std::vector<bool> under(bones.size(), false);
    std::string held(model);
    for (size_t i = 0; i < bones.size(); ++i) {
        const Bone& bone = bones[i];
        under[i] = bone.parent >= 0 && (size_t(bone.parent) == root || under[size_t(bone.parent)]);
        if (!under[i]) {
            continue;
        }
        const Transform rest = size_t(bone.parent) == root ? Decomposed(world[i]) : posed[i];
        WriteAt(held, bone.at + BoneFlags, (bone.flags & ~ValueFlags) | FlagsOf(rest));
        WriteAt(held, bone.at + BoneScale, rest.scale);
        WriteAt(held, bone.at + BoneRotate, std::array{ rest.rotation[0], rest.rotation[1], rest.rotation[2], 1.0f });
        WriteAt(held, bone.at + BoneTranslate, rest.translation);
    }
    return held;
}
