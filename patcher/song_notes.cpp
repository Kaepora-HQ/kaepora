#include "song_notes.h"

#include "bfres.h"
#include "bytes.h"
#include "materials.h"
#include "new_actor.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <numbers>
#include <vector>

namespace {

// Each song's color, in sRGB, is SoH's, from the song icons of its file select
// (soh/soh/Enhancements/cosmetics/FileSelectMoreInfo.cpp, lines 201 to 212, at 051e497).
struct SongColor {
    std::string_view song;
    std::array<uint8_t, 3> srgb;
};
constexpr std::array<SongColor, 12> SongColors = { {
    { "Item_Melody_ZeldaLullaby", { 224, 107, 255 } },
    { "Item_Melody_EponaSong", { 255, 195, 60 } },
    { "Item_Melody_SariaSong", { 127, 255, 137 } },
    { "Item_Melody_SunSong", { 255, 255, 60 } },
    { "Item_Melody_TimeSong", { 119, 236, 255 } },
    { "Item_Melody_StormSong", { 165, 165, 165 } },
    { "Item_Melody_ForestMinuet", { 150, 255, 100 } },
    { "Item_Melody_FireBolero", { 255, 80, 40 } },
    { "Item_Melody_WaterSerenade", { 100, 150, 255 } },
    { "Item_Melody_SpiritRequiem", { 255, 160, 0 } },
    { "Item_Melody_ShadowNocturne", { 255, 100, 255 } },
    { "Item_Melody_LightPrelude", { 255, 240, 100 } },
} };

// The rupee's model holds one shape on one bone, Skl_Root, which stands straight over the root, and one memory pool
// that holds the shape's indices at its start and its vertices after them.
constexpr size_t FresMemoryPool = 0xB0;
constexpr size_t PoolSize = 0x04;
constexpr size_t PoolOffset = 0x08;
constexpr size_t FmdlSkeleton = 0x18;
constexpr size_t FmdlVertices = 0x20;
constexpr size_t FmdlShapes = 0x28;
constexpr size_t SkeletonBones = 0x10;
constexpr size_t SkeletonMatrices = 0x18;
constexpr size_t BoneSize = 0x58;
constexpr size_t BoneTranslate = 0x4C;
constexpr size_t FvtxBufferSizes = 0x30;
constexpr size_t FvtxPoolOffset = 0x48;
constexpr size_t FvtxCount = 0x50;
constexpr size_t FshpMesh = 0x18;
constexpr size_t FshpBox = 0x38;
constexpr size_t FshpSphere = 0x40;
constexpr size_t FmshSubMeshes = 0x00;
constexpr size_t FmshIndexSize = 0x18;
constexpr size_t FmshCount = 0x2C;
constexpr size_t SubMeshCount = 0x04;
// A vertex: its position as four half floats, its normal and tangent as 10-10-10-2 signed normals, its place on the
// textures as two half floats, and its bone's index with three bytes of padding. The vertices start on a multiple of
// 256 bytes in the pool, as the rupee's do.
constexpr size_t VertexSize = 24;
constexpr size_t VertexPosition = 0;
constexpr size_t VertexNormal = 8;
constexpr size_t VertexTangent = 12;
constexpr size_t VertexPlace = 16;
constexpr size_t VertexAlignment = 256;
// The rupee's textures are gray, and this parameter colors them green, (0, 0.2879, 0.0043) in linear light.
constexpr std::string_view Body = "Mt_Body";
constexpr uint64_t Color = 0x68E131E72BCD91AD;
// The rupee's textures hold one patch for each of its facets, bright in the middle with a rim. Every vertex of the
// note takes the middle of the rupee's front face, where all six textures are plain, so no facet shows on the note.
constexpr std::array<float, 2> PlainPlace = { 0.411f, 0.788f };

using Point = std::array<float, 2>;
using Vec3 = std::array<float, 3>;

struct Vertex {
    Vec3 position;
    Vec3 normal;
    Vec3 tangent;
};

constexpr float HalfThickness = 0.035f;

Point Normalized(Point p) {
    const float length = std::hypot(p[0], p[1]);
    return { p[0] / length, p[1] / length };
}

struct Corner {
    uint16_t front;
    uint16_t back;
};

struct Mesh {
    std::vector<Vertex> vertices;
    std::vector<uint16_t> indices;

    uint16_t Add(Point at, float z, Vec3 normal, Vec3 tangent) {
        vertices.push_back({ { at[0], at[1], z }, normal, tangent });
        return uint16_t(vertices.size() - 1);
    }

    void TriangleFacingItsNormals(uint16_t a, uint16_t b, uint16_t c) {
        const Vec3 &pa = vertices[a].position, &pb = vertices[b].position, &pc = vertices[c].position;
        const Vec3 u{ pb[0] - pa[0], pb[1] - pa[1], pb[2] - pa[2] }, v{ pc[0] - pa[0], pc[1] - pa[1], pc[2] - pa[2] };
        const Vec3 face{ u[1] * v[2] - u[2] * v[1], u[2] * v[0] - u[0] * v[2], u[0] * v[1] - u[1] * v[0] };
        float facing = 0;
        for (int i = 0; i < 3; ++i) {
            facing += face[i] * (vertices[a].normal[i] + vertices[b].normal[i] + vertices[c].normal[i]);
        }
        indices.insert(indices.end(), { a, facing < 0 ? c : b, facing < 0 ? b : c });
    }

    void Wall(Corner a, Corner b) {
        TriangleFacingItsNormals(a.front, a.back, b.front);
        TriangleFacingItsNormals(b.front, a.back, b.back);
    }

    void ConvexPrism(std::vector<Point> outline, bool smooth) {
        float area = 0;
        for (size_t i = 0; i < outline.size(); ++i) {
            const Point &p = outline[i], &q = outline[(i + 1) % outline.size()];
            area += p[0] * q[1] - q[0] * p[1];
        }
        if (area < 0) {
            std::ranges::reverse(outline);
        }
        const size_t n = outline.size();
        for (const float z : { HalfThickness, -HalfThickness }) {
            std::vector<uint16_t> face;
            for (const Point& at : outline) {
                face.push_back(Add(at, z, { 0, 0, z > 0 ? 1.0f : -1.0f }, { 1, 0, 0 }));
            }
            for (size_t i = 1; i + 1 < n; ++i) {
                TriangleFacingItsNormals(face[0], face[i], face[i + 1]);
            }
        }
        std::vector<Point> outward;
        for (size_t i = 0; i < n; ++i) {
            const Point &p = outline[i], &q = outline[(i + 1) % n];
            outward.push_back(Normalized({ q[1] - p[1], p[0] - q[0] }));
        }
        const auto corner = [&](const Point& at, const Point& normal) -> Corner {
            return { Add(at, HalfThickness, { normal[0], normal[1], 0 }, { 0, 0, 1 }),
                     Add(at, -HalfThickness, { normal[0], normal[1], 0 }, { 0, 0, 1 }) };
        };
        if (smooth) {
            std::vector<Corner> corners;
            for (size_t i = 0; i < n; ++i) {
                const Point &before = outward[(i + n - 1) % n], &after = outward[i];
                corners.push_back(corner(outline[i], Normalized({ before[0] + after[0], before[1] + after[1] })));
            }
            for (size_t i = 0; i < n; ++i) {
                Wall(corners[i], corners[(i + 1) % n]);
            }
        } else {
            for (size_t i = 0; i < n; ++i) {
                const Corner from = corner(outline[i], outward[i]);
                Wall(from, corner(outline[(i + 1) % n], outward[i]));
            }
        }
    }
};

// An eighth note in the bone's space, where the rupee's shape stands about its middle.
Mesh EighthNote() {
    Mesh note;
    std::vector<Point> head;
    const float tilt = 25 * std::numbers::pi_v<float> / 180;
    for (int i = 0; i < 12; ++i) {
        const float angle = 2 * std::numbers::pi_v<float> * float(i) / 12;
        const float x = 0.068f * std::cos(angle), y = 0.048f * std::sin(angle);
        head.push_back(
            { -0.035f + x * std::cos(tilt) - y * std::sin(tilt), -0.125f + x * std::sin(tilt) + y * std::cos(tilt) });
    }
    note.ConvexPrism(head, true);
    note.ConvexPrism({ { 0.012f, -0.115f }, { 0.032f, -0.115f }, { 0.032f, 0.19f }, { 0.012f, 0.19f } }, false);
    const std::array<Point, 4> spine{ { { 0.032f, 0.19f }, { 0.078f, 0.135f }, { 0.098f, 0.06f }, { 0.08f, -0.01f } } };
    const std::array<float, 4> width{ 0.06f, 0.045f, 0.03f, 0.02f };
    for (size_t i = 0; i + 1 < spine.size(); ++i) {
        const auto lower = [&](size_t j) { return Point{ spine[j][0] - width[j] / 4, spine[j][1] - width[j] }; };
        note.ConvexPrism({ lower(i), lower(i + 1), spine[i + 1], spine[i] }, true);
    }
    return note;
}

const Mesh& Note() {
    static const Mesh note = EighthNote();
    return note;
}

std::array<Vec3, 2> Box() {
    Vec3 low = Note().vertices.front().position, high = low;
    for (const Vertex& vertex : Note().vertices) {
        for (int i = 0; i < 3; ++i) {
            low[i] = std::min(low[i], vertex.position[i]);
            high[i] = std::max(high[i], vertex.position[i]);
        }
    }
    return { low, high };
}

uint16_t Half(float value) {
    const uint32_t bits = std::bit_cast<uint32_t>(value);
    const uint32_t sign = bits >> 16 & 0x8000;
    const int32_t exponent = int32_t(bits >> 23 & 0xFF) - 127 + 15;
    if (exponent >= 31) {
        return uint16_t(sign | 0x7C00);
    }
    const int32_t shift = exponent >= 1 ? 13 : 14 - exponent;
    if (shift > 24) {
        return uint16_t(sign);
    }
    const uint32_t mantissa = (bits & 0x7FFFFF) | 0x800000;
    uint32_t half = (exponent >= 1 ? uint32_t(exponent - 1) << 10 : 0) + (mantissa >> shift);
    const uint32_t rest = mantissa & ((1u << shift) - 1), middle = 1u << (shift - 1);
    half += rest > middle || (rest == middle && (half & 1) != 0) ? 1 : 0;
    return uint16_t(sign | half);
}

uint32_t SignedNormal(const Vec3& v) {
    uint32_t packed = 1u << 30;
    for (int i = 0; i < 3; ++i) {
        packed |= (uint32_t(std::lround(std::clamp(v[i], -1.0f, 1.0f) * 511)) & 0x3FF) << 10 * i;
    }
    return packed;
}

float Linear(uint8_t srgb) {
    const float value = float(srgb) / 255;
    return value <= 0.04045f ? value / 12.92f : std::pow((value + 0.055f) / 1.055f, 2.4f);
}

// Where the bone the rupee's vertices hang on stands, which lifts them over the actor's origin.
Vec3 BoneTranslation(std::string_view rupee) {
    const uint64_t skeleton = ReadAt<uint64_t>(rupee, ReadAt<uint64_t>(rupee, FresModel) + FmdlSkeleton);
    const uint16_t bone = ReadAt<uint16_t>(rupee, ReadAt<uint64_t>(rupee, skeleton + SkeletonMatrices));
    return ReadAt<Vec3>(rupee, ReadAt<uint64_t>(rupee, skeleton + SkeletonBones) + bone * BoneSize + BoneTranslate);
}

} // namespace

bool IsSong(std::string_view actor) {
    return std::ranges::find(SongColors, actor, &SongColor::song) != SongColors.end();
}

std::string NotePath(std::string_view song) {
    return std::format("Model/{}.Obj_Rupee.bfres.zs", song);
}

std::string NoteModel(std::string_view rupee, std::string_view song) {
    const Mesh& note = Note();
    const uint64_t fmdl = ReadAt<uint64_t>(rupee, FresModel);
    const uint64_t vertices = ReadAt<uint64_t>(rupee, fmdl + FmdlVertices);
    const uint64_t shape = ReadAt<uint64_t>(rupee, fmdl + FmdlShapes);
    const uint64_t mesh = ReadAt<uint64_t>(rupee, shape + FshpMesh);
    const uint64_t pool = ReadAt<uint64_t>(rupee, FresMemoryPool);
    const size_t indexBytes = AlignUp(note.indices.size() * sizeof(uint16_t), VertexAlignment);
    std::string memory(ReadAt<uint32_t>(rupee, pool + PoolSize), '\0');
    std::memcpy(memory.data(), note.indices.data(), note.indices.size() * sizeof(uint16_t));
    const auto [low, high] = Box();
    for (size_t i = 0; i < note.vertices.size(); ++i) {
        const Vertex& vertex = note.vertices[i];
        const size_t at = indexBytes + i * VertexSize;
        const auto [x, y, z] = vertex.position;
        WriteAt(memory, at + VertexPosition, std::array{ Half(x), Half(y), Half(z), Half(1) });
        WriteAt(memory, at + VertexNormal, SignedNormal(vertex.normal));
        WriteAt(memory, at + VertexTangent, SignedNormal(vertex.tangent));
        WriteAt(memory, at + VertexPlace, std::array{ Half(PlainPlace[0]), Half(PlainPlace[1]) });
    }
    std::string model(rupee);
    model.replace(ReadAt<uint64_t>(rupee, pool + PoolOffset), memory.size(), memory);

    const uint32_t indexCount = uint32_t(note.indices.size());
    WriteAt(model, vertices + FvtxCount, uint32_t(note.vertices.size()));
    WriteAt(model, vertices + FvtxPoolOffset, uint32_t(indexBytes));
    WriteAt(model, ReadAt<uint64_t>(model, vertices + FvtxBufferSizes), uint32_t(note.vertices.size() * VertexSize));
    WriteAt(model, mesh + FmshCount, indexCount);
    WriteAt(model, ReadAt<uint64_t>(model, mesh + FmshSubMeshes) + SubMeshCount, indexCount);
    WriteAt(model, ReadAt<uint64_t>(model, mesh + FmshIndexSize), uint32_t(indexCount * sizeof(uint16_t)));
    // The shape's box and its one sub-mesh's, each a center and a half extent, and the sphere around them.
    Vec3 center, half;
    for (int i = 0; i < 3; ++i) {
        center[i] = (low[i] + high[i]) / 2;
        half[i] = (high[i] - low[i]) / 2;
    }
    const uint64_t box = ReadAt<uint64_t>(model, shape + FshpBox);
    WriteAt(model, box, std::array{ center, half, center, half });
    WriteAt(model, ReadAt<uint64_t>(model, shape + FshpSphere),
            std::array{ center[0], center[1], center[2], std::hypot(half[0], half[1], half[2]) });
    const auto [red, green, blue] = std::ranges::find(SongColors, song, &SongColor::song)->srgb;
    return SetMaterialParameter(model, Body, Color, { Linear(red), Linear(green), Linear(blue), 1 });
}

void ShowNote(sarc::Files& songPack, std::string_view song) {
    std::string& member = songPack.at(std::format("Component/ModelInfo/{}.engine__component__ModelInfo.bgyml", song));
    byml::Document info = byml::Parse(member);
    Value(info.root, "ModelProjectName").string = song;
    member = byml::Write(info);
}

void ShowNote(byml::Node& songRow, std::string_view song, std::string_view rupee) {
    Value(songRow, "ModelProjectName").string = song;
    const auto [low, high] = Box();
    const Vec3 lift = BoneTranslation(rupee);
    for (int i = 0; i < 3; ++i) {
        const std::string_view axis = std::array{ "X", "Y", "Z" }[i];
        Value(Value(songRow, "ModelAabbMin"), axis).scalar = std::bit_cast<uint32_t>(low[i] + lift[i]);
        Value(Value(songRow, "ModelAabbMax"), axis).scalar = std::bit_cast<uint32_t>(high[i] + lift[i]);
    }
}
