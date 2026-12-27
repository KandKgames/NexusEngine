#pragma once
#include "renderer/Device.hpp"
#include <set>
#include "animation/Rig.hpp"
namespace nx {
struct Triangle {
    vec3 a, b, c;
    unsigned influence[3]{};
};
struct Influence {
    vec3 bind;
    vec4 joints, weights;
};
struct Mesh {
    Rig rig;
    std::vector<Influence> influences;
    std::vector<Triangle> triangles;
    Packet tree;
    fs::file_time_type stamp{};
};
struct Geometry {
    std::map<std::string, Mesh> meshes;
    struct Image {
        Packet tree;
        fs::file_time_type stamp{};
    };
    std::map<std::string, Image> images;
    size_t image(Packet&, const std::string&);
    std::string error;
    size_t triangles{};
    float elapsed{};
    Mesh& load(const std::string& path);
    Packet pack(const Scene&, const View&, int w, int h, const std::set<Id>& selection, bool grid);
    Id pick(const Scene&, const View&, float aspect, vec2 ndc);
};
} // namespace nx
