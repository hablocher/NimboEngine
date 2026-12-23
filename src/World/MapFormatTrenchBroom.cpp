/**
 * @file
 * @brief Parser e escritor do formato Quake/TrenchBroom, incluindo brushes e entidades.
 * @see https://trenchbroom.github.io/manual/latest/
 */
#include "nimbo/world/MapFormatTrenchBroom.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

namespace nimbo::world {

namespace {

/// Face definida por três pontos e pelo plano normal/distância usado na interseção de brushes.
struct PlaneFace {
    physics::Vector3 p1{};
    physics::Vector3 p2{};
    physics::Vector3 p3{};
    physics::Vector3 normal{};
    float dist{0.0F};
    std::string texture{};
};

/// Sólido convexo produzido pela interseção dos semiespaços de suas faces.
struct ParsedBrush {
    std::string name{};
    physics::Vector3 color{1.0F, 1.0F, 1.0F};
    bool hasCustomColor{false};
    std::vector<PlaneFace> faces{};
    std::vector<physics::Vector3> vertices{};
};

struct ParsedEntity {
    std::unordered_map<std::string, std::string> properties{};
    std::vector<ParsedBrush> brushes{};
};

physics::Vector3 cross(const physics::Vector3& a, const physics::Vector3& b) noexcept {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

float dot(const physics::Vector3& a, const physics::Vector3& b) noexcept {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

float length(const physics::Vector3& v) noexcept {
    return std::sqrt(dot(v, v));
}

physics::Vector3 normalize(const physics::Vector3& v) noexcept {
    const float l = length(v);
    if (l < 1e-6F) {
        return {0.0F, 0.0F, 0.0F};
    }
    return {v.x / l, v.y / l, v.z / l};
}

std::string npcClass(std::string_view type) {
    if (type.ends_with("_npc")) return "npc_" + std::string(type.substr(0, type.size() - 4));
    return std::string(type);
}

std::string npcType(std::string_view classname) {
    if (classname.starts_with("npc_")) return std::string(classname.substr(4)) + "_npc";
    return std::string(classname);
}

physics::Vector3 defaultColorForMaterial(std::string_view mat) {
    if (mat.find("Grass") != std::string_view::npos || mat.find("grass") != std::string_view::npos) {
        return {0.88F, 0.96F, 0.88F};
    }
    if (mat.find("Bark") != std::string_view::npos || mat.find("bark") != std::string_view::npos) {
        return {0.90F, 0.86F, 0.82F};
    }
    if (mat.find("Foliage") != std::string_view::npos || mat.find("Canopy") != std::string_view::npos) {
        return {0.86F, 0.95F, 0.86F};
    }
    if (mat.find("Floor") != std::string_view::npos) {
        return {0.88F, 0.86F, 0.82F};
    }
    if (mat.find("Wall") != std::string_view::npos) {
        return {0.90F, 0.88F, 0.84F};
    }
    if (mat.find("Stair") != std::string_view::npos) {
        return {0.92F, 0.90F, 0.86F};
    }
    if (mat.find("Platform") != std::string_view::npos) {
        return {0.88F, 0.86F, 0.82F};
    }
    if (mat.find("Ramp") != std::string_view::npos) {
        return {0.95F, 0.78F, 0.48F};
    }
    if (mat.find("Ladder") != std::string_view::npos) {
        return {0.98F, 0.90F, 0.30F};
    }
    return {0.90F, 0.90F, 0.90F};
}

void writeValve220Plane(
    std::ostringstream& ss,
    const physics::Vector3& p1,
    const physics::Vector3& p2,
    const physics::Vector3& p3,
    std::string_view texture,
    const physics::Vector3& normal,
    bool valve220) {

    ss << "( " << p1.x << " " << p1.y << " " << p1.z << " ) "
       << "( " << p2.x << " " << p2.y << " " << p2.z << " ) "
       << "( " << p3.x << " " << p3.y << " " << p3.z << " ) "
       << (texture.empty() ? "NimboWallMaterial" : texture) << " ";

    if (valve220) {
        // Alinhamento de textura padrão Valve 220
        if (std::abs(normal.z) > 0.7F) {
            ss << "[ 1 0 0 0 ] [ 0 -1 0 0 ] 0 0.25 0.25\n";
        } else if (std::abs(normal.x) > 0.7F) {
            ss << "[ 0 1 0 0 ] [ 0 0 -1 0 ] 0 0.25 0.25\n";
        } else {
            ss << "[ 1 0 0 0 ] [ 0 0 -1 0 ] 0 0.25 0.25\n";
        }
    } else {
        // Quake standard
        ss << "0 0 0 0.25 0.25\n";
    }
}

void writeBoxBrush(
    std::ostringstream& ss,
    const StaticBox& box,
    float scale,
    bool valve220) {

    ss << "// box: " << box.name << "\n";
    ss << "// color: " << box.red << " " << box.green << " " << box.blue << "\n";
    ss << "{\n";

    const physics::Vector3 tbMin = MapFormatTrenchBroom::toTrenchBroomCoords(
        {box.position.x - box.halfExtent.x,
         box.position.y - box.halfExtent.y,
         box.position.z + box.halfExtent.z}, scale);

    const physics::Vector3 tbMax = MapFormatTrenchBroom::toTrenchBroomCoords(
        {box.position.x + box.halfExtent.x,
         box.position.y + box.halfExtent.y,
         box.position.z - box.halfExtent.z}, scale);

    const float x1 = std::min(tbMin.x, tbMax.x);
    const float x2 = std::max(tbMin.x, tbMax.x);
    const float y1 = std::min(tbMin.y, tbMax.y);
    const float y2 = std::max(tbMin.y, tbMax.y);
    const float z1 = std::min(tbMin.z, tbMax.z);
    const float z2 = std::max(tbMin.z, tbMax.z);

    const std::string_view mat = box.materialName;

    // 1. Bottom face (-Z)
    writeValve220Plane(ss, {x1, y1, z1}, {x2, y1, z1}, {x1, y2, z1}, mat, {0.0F, 0.0F, -1.0F}, valve220);
    // 2. Top face (+Z)
    writeValve220Plane(ss, {x2, y2, z2}, {x2, y1, z2}, {x1, y2, z2}, mat, {0.0F, 0.0F, 1.0F}, valve220);
    // 3. North face (+Y)
    writeValve220Plane(ss, {x2, y2, z2}, {x1, y2, z2}, {x2, y2, z1}, mat, {0.0F, 1.0F, 0.0F}, valve220);
    // 4. South face (-Y)
    writeValve220Plane(ss, {x1, y1, z1}, {x1, y1, z2}, {x2, y1, z1}, mat, {0.0F, -1.0F, 0.0F}, valve220);
    // 5. West face (-X)
    writeValve220Plane(ss, {x1, y1, z1}, {x1, y2, z1}, {x1, y1, z2}, mat, {-1.0F, 0.0F, 0.0F}, valve220);
    // 6. East face (+X)
    writeValve220Plane(ss, {x2, y2, z2}, {x2, y2, z1}, {x2, y1, z2}, mat, {1.0F, 0.0F, 0.0F}, valve220);

    ss << "}\n";
}

void writeRampBrush(
    std::ostringstream& ss,
    const StaticRamp& ramp,
    float scale,
    bool valve220) {

    ss << "// ramp: " << ramp.name << "\n";
    ss << "// color: " << ramp.red << " " << ramp.green << " " << ramp.blue << "\n";
    ss << "{\n";

    // Direção e vetor lateral unitário em Nimbo
    const physics::Vector3 d = normalize(ramp.direction);
    const physics::Vector3 u{-d.z, 0.0F, d.x};

    const float halfW = ramp.width * 0.5F;
    const float len = ramp.length;
    const float h = ramp.height;

    // Vértices em coordenadas Nimbo
    const physics::Vector3 v0{ramp.baseCenter.x - u.x * halfW, ramp.baseCenter.y, ramp.baseCenter.z - u.z * halfW};
    const physics::Vector3 v1{ramp.baseCenter.x + u.x * halfW, ramp.baseCenter.y, ramp.baseCenter.z + u.z * halfW};
    const physics::Vector3 v2{v1.x + d.x * len, ramp.baseCenter.y, v1.z + d.z * len};
    const physics::Vector3 v3{v0.x + d.x * len, ramp.baseCenter.y, v0.z + d.z * len};
    const physics::Vector3 v4{v3.x, ramp.baseCenter.y + h, v3.z};
    const physics::Vector3 v5{v2.x, ramp.baseCenter.y + h, v2.z};

    // Converter para coordenadas TrenchBroom
    const physics::Vector3 p0 = MapFormatTrenchBroom::toTrenchBroomCoords(v0, scale);
    const physics::Vector3 p1 = MapFormatTrenchBroom::toTrenchBroomCoords(v1, scale);
    const physics::Vector3 p2 = MapFormatTrenchBroom::toTrenchBroomCoords(v2, scale);
    const physics::Vector3 p3 = MapFormatTrenchBroom::toTrenchBroomCoords(v3, scale);
    const physics::Vector3 p4 = MapFormatTrenchBroom::toTrenchBroomCoords(v4, scale);
    const physics::Vector3 p5 = MapFormatTrenchBroom::toTrenchBroomCoords(v5, scale);

    const std::string_view mat = ramp.materialName;

    // 1. Bottom face (p0, p1, p3)
    writeValve220Plane(ss, p0, p1, p3, mat, {0.0F, 0.0F, -1.0F}, valve220);
    // 2. Back face (p3, p2, p4)
    const physics::Vector3 backNorm = normalize(cross({p4.x - p3.x, p4.y - p3.y, p4.z - p3.z},
                                                      {p2.x - p3.x, p2.y - p3.y, p2.z - p3.z}));
    writeValve220Plane(ss, p3, p2, p4, mat, backNorm, valve220);
    // 3. Slope face (p0, p5, p1)
    const physics::Vector3 slopeNorm = normalize(cross({p1.x - p0.x, p1.y - p0.y, p1.z - p0.z},
                                                       {p5.x - p0.x, p5.y - p0.y, p5.z - p0.z}));
    writeValve220Plane(ss, p0, p5, p1, mat, slopeNorm, valve220);
    // 4. Side left (p0, p3, p4)
    const physics::Vector3 leftNorm = normalize(cross({p4.x - p0.x, p4.y - p0.y, p4.z - p0.z},
                                                      {p3.x - p0.x, p3.y - p0.y, p3.z - p0.z}));
    writeValve220Plane(ss, p0, p3, p4, mat, leftNorm, valve220);
    // 5. Side right (p1, p5, p2)
    const physics::Vector3 rightNorm = normalize(cross({p2.x - p1.x, p2.y - p1.y, p2.z - p1.z},
                                                       {p5.x - p1.x, p5.y - p1.y, p5.z - p1.z}));
    writeValve220Plane(ss, p1, p5, p2, mat, rightNorm, valve220);

    ss << "}\n";
}

/// Resolve a interseção tridimensional de 3 planos utilizando a Regra de Cramer e o Produto Misto.
///
/// ### Fundamentação Matemática:
/// Dados 3 planos em forma hessiana:
/// \f$ \vec{n}_1 \cdot \vec{x} = d_1 \f$
/// \f$ \vec{n}_2 \cdot \vec{x} = d_2 \f$
/// \f$ \vec{n}_3 \cdot \vec{x} = d_3 \f$
///
/// O determinante da matriz dos vetores normais é o produto misto (escalar triplo):
/// \f$ \det = \vec{n}_1 \cdot (\vec{n}_2 \times \vec{n}_3) \f$
///
/// Se \f$ |\det| \approx 0 \f$, os planos são paralelos ou suas normais são coplanares (não há ponto único de interseção).
/// Caso contrário, a solução única para o ponto de interseção \f$ \vec{p} \f$ é:
/// \f$ \vec{p} = \frac{d_1 (\vec{n}_2 \times \vec{n}_3) + d_2 (\vec{n}_3 \times \vec{n}_1) + d_3 (\vec{n}_1 \times \vec{n}_2)}{\det} \f$
///
/// Wikis para estudo:
/// - Interseção de três planos: https://en.wikipedia.org/wiki/Plane%E2%80%93plane_intersection
/// - Produto misto / Produto triplo escalar: https://en.wikipedia.org/wiki/Triple_product
/// - Regra de Cramer: https://en.wikipedia.org/wiki/Cramer%27s_rule
bool solvePlaneTriplet(
    const PlaneFace& f1,
    const PlaneFace& f2,
    const PlaneFace& f3,
    physics::Vector3& outIntersection) {

    const physics::Vector3 c23 = cross(f2.normal, f3.normal);
    const float det = dot(f1.normal, c23);
    if (std::abs(det) < 1e-5F) {
        return false;
    }

    const physics::Vector3 c31 = cross(f3.normal, f1.normal);
    const physics::Vector3 c12 = cross(f1.normal, f2.normal);

    outIntersection = {
        (f1.dist * c23.x + f2.dist * c31.x + f3.dist * c12.x) / det,
        (f1.dist * c23.y + f2.dist * c31.y + f3.dist * c12.y) / det,
        (f1.dist * c23.z + f2.dist * c31.z + f3.dist * c12.z) / det
    };
    return true;
}

/// Computa todos os vértices reais de um brush convexo a partir da interseção de seus semiespaços (planos).
///
/// ### Algoritmo de Convex Polyhedron Vertex Enumeration:
/// 1. Seleciona todas as combinações de 3 planos (\f$ C(N, 3) \f$).
/// 2. Calcula o ponto de interseção via `solvePlaneTriplet`.
/// 3. Filtra pontos que violam qualquer um dos outros \f$ N - 3 \f$ planos:
///    Se para qualquer plano \f$ m \f$, \f$ \vec{n}_m \cdot \vec{p} > d_m + \epsilon \f$, o ponto está no exterior
///    do sólido convexo e é descartado.
/// 4. Desduplica vértices coincidentes por proximidade euclidiana (\f$ L_2 < 0.1 \f$).
///
/// Wikis para estudo:
/// - Convex Hull / Vertex Enumeration: https://en.wikipedia.org/wiki/Vertex_enumeration_problem
/// - Half-space intersection: https://en.wikipedia.org/wiki/Half-space_(geometry)
void computeBrushVertices(ParsedBrush& brush) {
    brush.vertices.clear();
    const std::size_t n = brush.faces.size();
    if (n < 4) {
        return;
    }

    for (std::size_t i = 0; i < n; ++i) {
        for (std::size_t j = i + 1; j < n; ++j) {
            for (std::size_t k = j + 1; k < n; ++k) {
                physics::Vector3 p{};
                if (!solvePlaneTriplet(brush.faces[i], brush.faces[j], brush.faces[k], p)) {
                    continue;
                }

                // Verifica se o ponto está dentro ou na borda de todos os outros planos
                bool inside = true;
                for (std::size_t m = 0; m < n; ++m) {
                    if (dot(brush.faces[m].normal, p) > brush.faces[m].dist + 1.0F) {
                        inside = false;
                        break;
                    }
                }

                if (inside) {
                    // Evitar duplicatas próximas
                    bool duplicate = false;
                    for (const auto& existing : brush.vertices) {
                        const float dx = existing.x - p.x;
                        const float dy = existing.y - p.y;
                        const float dz = existing.z - p.z;
                        if (dx * dx + dy * dy + dz * dz < 0.01F) {
                            duplicate = true;
                            break;
                        }
                    }
                    if (!duplicate) {
                        brush.vertices.push_back(p);
                    }
                }
            }
        }
    }
}

/// Determina se um brush é uma AABB (Axis-Aligned Bounding Box) perfeita de 6 faces.
/// Se for AABB, a engine pode otimizá-lo como `StaticBoxDefinition` padrão (alta performance no Jolt Physics).
/// Caso contrário, o sólido será tratado como malha poligonal convexa genérica (`StaticPolygonMesh`).
///
/// Wiki: https://en.wikipedia.org/wiki/Minimum_bounding_box#Axis-aligned_bounding_box
bool isAxisAlignedBox(const ParsedBrush& brush) {
    if (brush.faces.size() != 6 || brush.vertices.size() != 8) {
        return false;
    }
    for (const auto& f : brush.faces) {
        const float ax = std::abs(f.normal.x);
        const float ay = std::abs(f.normal.y);
        const float az = std::abs(f.normal.z);
        const bool isX = (ax > 0.98F && ay < 0.05F && az < 0.05F);
        const bool isY = (ay > 0.98F && ax < 0.05F && az < 0.05F);
        const bool isZ = (az > 0.98F && ax < 0.05F && ay < 0.05F);
        if (!isX && !isY && !isZ) {
            return false;
        }
    }
    return true;
}

/// Triangula um brush convexo genérico para renderização e física de colisão.
///
/// ### Algoritmo de Triangulação de Polígonos Convexos em 3D:
/// 1. **Coleta de Vértices Coplanar**: Para cada plano do brush, localiza os vértices cuja distância
///    ao plano é menor que uma tolerância numérica (\f$ |\vec{n} \cdot \vec{v} - d| < 0.5 \f$).
/// 2. **Projeção em Base Ortonormal 2D Local**:
///    Calcula o centroide da face e constrói uma base ortonormal (\f$ \vec{u}, \vec{v} \f$) no plano da face
///    a partir do vetor normal \f$ \vec{n} \f$ via produto vetorial:
///    \f$ \vec{u} = \frac{\vec{up} \times \vec{n}}{\|\vec{up} \times \vec{n}\|} \f$, \f$ \vec{v} = \vec{n} \times \vec{u} \f$.
/// 3. **Ordenação Azimutal Anti-Horária**:
///    Ordena os vértices pelo ângulo polar \f$ \theta = \text{atan2}(\vec{d} \cdot \vec{v}, \vec{d} \cdot \vec{u}) \f$.
///    Isso garante a ordem correta de enrolamento (*winding order*) dos triângulos para culling de face traseira.
/// 4. **Leque de Triângulos (Triangle Fan)**:
///    Gera os triângulos conectando o vértice base 0 aos pares subsequentes \f$ (0, i, i+1) \f$.
///
/// Wikis para estudo:
/// - Triangulação de polígonos: https://en.wikipedia.org/wiki/Polygon_triangulation
/// - Winding order / Back-face culling: https://en.wikipedia.org/wiki/Back-face_culling
/// - Base ortonormal: https://en.wikipedia.org/wiki/Orthonormal_basis
StaticPolygonMesh triangulateBrush(
    const ParsedBrush& brush,
    std::string_view name,
    std::string_view matName,
    const physics::Vector3& col,
    float scale) {

    StaticPolygonMesh mesh;
    mesh.name = std::string(name);
    mesh.materialName = std::string(matName);
    mesh.red = col.x;
    mesh.green = col.y;
    mesh.blue = col.z;

    mesh.aabbMin = {1e9F, 1e9F, 1e9F};
    mesh.aabbMax = {-1e9F, -1e9F, -1e9F};

    if (brush.vertices.size() < 4) {
        return mesh;
    }

    for (const auto& face : brush.faces) {
        // 1. Identificar vértices do brush que pertencem a esta face
        std::vector<physics::Vector3> faceVerts;
        for (const auto& v : brush.vertices) {
            const float planeDist = dot(face.normal, v);
            if (std::abs(planeDist - face.dist) < 0.5F) {
                faceVerts.push_back(v);
            }
        }

        if (faceVerts.size() < 3) {
            continue;
        }

        // 2. Calcular centro da face (em coordenadas TrenchBroom)
        physics::Vector3 center{0.0F, 0.0F, 0.0F};
        for (const auto& v : faceVerts) {
            center.x += v.x;
            center.y += v.y;
            center.z += v.z;
        }
        center.x /= static_cast<float>(faceVerts.size());
        center.y /= static_cast<float>(faceVerts.size());
        center.z /= static_cast<float>(faceVerts.size());

        // 3. Eixos ortogonais no plano da face
        const physics::Vector3 up = (std::abs(face.normal.z) < 0.9F)
            ? physics::Vector3{0.0F, 0.0F, 1.0F}
            : physics::Vector3{0.0F, 1.0F, 0.0F};
        const physics::Vector3 u = normalize(cross(up, face.normal));
        const physics::Vector3 v = cross(face.normal, u);

        // 4. Ordenar vértices em sentido anti-horário em torno da normal externa
        std::sort(faceVerts.begin(), faceVerts.end(), [&](const physics::Vector3& a, const physics::Vector3& b) {
            const float angleA = std::atan2(dot({a.x - center.x, a.y - center.y, a.z - center.z}, v),
                                            dot({a.x - center.x, a.y - center.y, a.z - center.z}, u));
            const float angleB = std::atan2(dot({b.x - center.x, b.y - center.y, b.z - center.z}, v),
                                            dot({b.x - center.x, b.y - center.y, b.z - center.z}, u));
            return angleA < angleB;
        });

        // 5. Converter normal para coordenadas Nimbo
        const physics::Vector3 nimboNorm = normalize(MapFormatTrenchBroom::toNimboCoords(face.normal, 1.0F));

        const auto baseIndex = static_cast<unsigned short>(mesh.vertices.size());
        for (const auto& tbV : faceVerts) {
            const physics::Vector3 nv = MapFormatTrenchBroom::toNimboCoords(tbV, scale);
            mesh.vertices.push_back(nv);
            mesh.normals.push_back(nimboNorm);

            mesh.aabbMin.x = std::min(mesh.aabbMin.x, nv.x);
            mesh.aabbMin.y = std::min(mesh.aabbMin.y, nv.y);
            mesh.aabbMin.z = std::min(mesh.aabbMin.z, nv.z);
            mesh.aabbMax.x = std::max(mesh.aabbMax.x, nv.x);
            mesh.aabbMax.y = std::max(mesh.aabbMax.y, nv.y);
            mesh.aabbMax.z = std::max(mesh.aabbMax.z, nv.z);
        }

        // 6. Triangulação em leque (triangle fan)
        for (std::size_t i = 1; i + 1 < faceVerts.size(); ++i) {
            const auto i0 = baseIndex;
            const auto i1 = static_cast<unsigned short>(baseIndex + i);
            const auto i2 = static_cast<unsigned short>(baseIndex + i + 1);

            const physics::Vector3 e1{
                mesh.vertices[i1].x - mesh.vertices[i0].x,
                mesh.vertices[i1].y - mesh.vertices[i0].y,
                mesh.vertices[i1].z - mesh.vertices[i0].z
            };
            const physics::Vector3 e2{
                mesh.vertices[i2].x - mesh.vertices[i0].x,
                mesh.vertices[i2].y - mesh.vertices[i0].y,
                mesh.vertices[i2].z - mesh.vertices[i0].z
            };
            const physics::Vector3 triNorm = cross(e1, e2);

            if (dot(triNorm, nimboNorm) < 0.0F) {
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i2);
                mesh.indices.push_back(i1);
            } else {
                mesh.indices.push_back(i0);
                mesh.indices.push_back(i1);
                mesh.indices.push_back(i2);
            }
        }
    }

    return mesh;
}

} // namespace

physics::Vector3 MapFormatTrenchBroom::toTrenchBroomCoords(
    const physics::Vector3& v,
    float scale) noexcept {

    return {
        v.x * scale,
        -v.z * scale,
        v.y * scale
    };
}

physics::Vector3 MapFormatTrenchBroom::toNimboCoords(
    const physics::Vector3& v,
    float scale) noexcept {

    if (std::abs(scale) < 1e-6F) {
        return {0.0F, 0.0F, 0.0F};
    }
    return {
        v.x / scale,
        v.z / scale,
        -v.y / scale
    };
}

std::string MapFormatTrenchBroom::exportToMapString(
    const MapDefinition& map,
    const TrenchBroomConfig& config) {

    std::ostringstream ss;
    ss << std::fixed << std::setprecision(4);

    // Entity 0: worldspawn
    ss << "// entity 0\n";
    ss << "{\n";
    ss << "\"classname\" \"worldspawn\"\n";
    ss << "\"map_name\" \"" << map.name << "\"\n";
    for (const auto& [k, v] : map.customProperties) {
        ss << "\"" << k << "\" \"" << v << "\"\n";
    }
    if (!map.customProperties.contains("_tb_mod") && !config.gameName.empty()) {
        ss << "\"_tb_mod\" \"" << config.gameName << "\"\n";
    }

    // Exportar caixas estáticas
    for (const auto& box : map.staticBoxes) {
        writeBoxBrush(ss, box, config.scale, config.exportValve220);
    }

    // Exportar degraus de escadas como caixas estáticas adicionais
    for (const auto& stair : map.staircases) {
        auto stepBoxes = stair.generateStepBoxes();
        for (const auto& box : stepBoxes) {
            writeBoxBrush(ss, box, config.scale, config.exportValve220);
        }
    }

    // Exportar rampas como cunhas de 5 planos dentro do worldspawn
    for (const auto& ramp : map.ramps) {
        writeRampBrush(ss, ramp, config.scale, config.exportValve220);
    }

    ss << "}\n";

    int entityIndex = 1;

    // Exportar escadas verticais como func_ladder
    for (const auto& ladder : map.ladders) {
        ss << "// entity " << entityIndex++ << "\n";
        ss << "{\n";
        ss << "\"classname\" \"func_ladder\"\n";
        ss << "\"targetname\" \"" << ladder.name << "\"\n";
        ss << "\"material\" \"" << ladder.materialName << "\"\n";
        ss << "\"color\" \"" << ladder.red << " " << ladder.green << " " << ladder.blue << "\"\n";
        ss << "\"outwardNormal\" \"" << ladder.outwardNormal.x << " " << ladder.outwardNormal.y << " " << ladder.outwardNormal.z << "\"\n";

        // Cria caixa representativa para a escada
        StaticBox ladderBox;
        ladderBox.name = ladder.name;
        ladderBox.position = {
            ladder.bottomCenter.x,
            ladder.bottomCenter.y + ladder.height * 0.5F,
            ladder.bottomCenter.z
        };
        ladderBox.halfExtent = {
            ladder.width * 0.5F,
            ladder.height * 0.5F,
            ladder.triggerDepth * 0.5F
        };
        ladderBox.materialName = ladder.materialName;
        ladderBox.red = ladder.red;
        ladderBox.green = ladder.green;
        ladderBox.blue = ladder.blue;

        writeBoxBrush(ss, ladderBox, config.scale, config.exportValve220);
        ss << "}\n";
    }

    // Exportar entidades de ponto
    for (const auto& entity : map.entities) {
        ss << "// entity " << entityIndex++ << "\n";
        ss << "{\n";

        const physics::Vector3 tbPos = toTrenchBroomCoords(entity.position, config.scale);

        if (entity.type == "player_spawn") {
            ss << "\"classname\" \"info_player_start\"\n";
            ss << "\"targetname\" \"" << entity.name << "\"\n";
            ss << "\"origin\" \"" << tbPos.x << " " << tbPos.y << " " << tbPos.z << "\"\n";
            ss << "\"angle\" \"0\"\n";
        } else if (entity.type.ends_with("_npc")) {
            ss << "\"classname\" \"" << npcClass(entity.type) << "\"\n";
            ss << "\"targetname\" \"" << entity.name << "\"\n";
            ss << "\"origin\" \"" << tbPos.x << " " << tbPos.y << " " << tbPos.z << "\"\n";
            for (const auto& [pk, pv] : entity.properties) {
                ss << "\"" << pk << "\" \"" << pv << "\"\n";
            }
        } else {
            ss << "\"classname\" \"" << entity.type << "\"\n";
            ss << "\"targetname\" \"" << entity.name << "\"\n";
            ss << "\"origin\" \"" << tbPos.x << " " << tbPos.y << " " << tbPos.z << "\"\n";
            for (const auto& [pk, pv] : entity.properties) {
                ss << "\"" << pk << "\" \"" << pv << "\"\n";
            }
        }
        ss << "}\n";
    }

    return ss.str();
}

MapDefinition MapFormatTrenchBroom::importFromMapString(
    std::string_view mapText,
    const TrenchBroomConfig& config) {

    MapDefinition map;
    std::vector<ParsedEntity> entities;

    std::string lastBoxName{};
    physics::Vector3 lastColor{1.0F, 1.0F, 1.0F};
    bool hasLastColor = false;

    // Parser baseado em linhas e blocos {}
    std::istringstream stream{std::string(mapText)};
    std::string line;

    bool inEntity = false;
    bool inBrush = false;

    ParsedEntity currentEntity;
    ParsedBrush currentBrush;

    while (std::getline(stream, line)) {
        // Remover espaços em branco à esquerda
        std::size_t start = line.find_first_not_of(" \t\r\n");
        if (start == std::string::npos) {
            continue;
        }
        std::string_view trimmed = std::string_view(line).substr(start);

        // Metadados em comentários
        if (trimmed.starts_with("//")) {
            if (trimmed.find("box:") != std::string_view::npos) {
                auto pos = trimmed.find("box:");
                lastBoxName = std::string(trimmed.substr(pos + 4));
                auto trimName = lastBoxName.find_first_not_of(" \t");
                if (trimName != std::string::npos) {
                    lastBoxName = lastBoxName.substr(trimName);
                }
            } else if (trimmed.find("ramp:") != std::string_view::npos) {
                auto pos = trimmed.find("ramp:");
                lastBoxName = std::string(trimmed.substr(pos + 5));
                auto trimName = lastBoxName.find_first_not_of(" \t");
                if (trimName != std::string::npos) {
                    lastBoxName = lastBoxName.substr(trimName);
                }
            } else if (trimmed.find("color:") != std::string_view::npos) {
                auto pos = trimmed.find("color:");
                std::istringstream css{std::string(trimmed.substr(pos + 6))};
                css >> lastColor.x >> lastColor.y >> lastColor.z;
                hasLastColor = true;
            }
            continue;
        }

        if (trimmed.starts_with("{")) {
            if (!inEntity) {
                inEntity = true;
                currentEntity = ParsedEntity{};
            } else if (!inBrush) {
                inBrush = true;
                currentBrush = ParsedBrush{};
                currentBrush.name = lastBoxName;
                currentBrush.color = lastColor;
                currentBrush.hasCustomColor = hasLastColor;
                lastBoxName.clear();
                hasLastColor = false;
            }
            continue;
        }

        if (trimmed.starts_with("}")) {
            if (inBrush) {
                inBrush = false;
                computeBrushVertices(currentBrush);
                currentEntity.brushes.push_back(currentBrush);
            } else if (inEntity) {
                inEntity = false;
                entities.push_back(currentEntity);
            }
            continue;
        }

        if (inBrush) {
            // Linha de plano de face: ( x1 y1 z1 ) ( x2 y2 z2 ) ( x3 y3 z3 ) TEXTURE ...
            if (trimmed.starts_with("(")) {
                PlaneFace face;
                std::istringstream lss{std::string(trimmed)};
                char paren = 0;
                if (lss >> paren >> face.p1.x >> face.p1.y >> face.p1.z >> paren
                        >> paren >> face.p2.x >> face.p2.y >> face.p2.z >> paren
                        >> paren >> face.p3.x >> face.p3.y >> face.p3.z >> paren) {
                    lss >> face.texture;
                    const physics::Vector3 v12{face.p2.x - face.p1.x, face.p2.y - face.p1.y, face.p2.z - face.p1.z};
                    const physics::Vector3 v13{face.p3.x - face.p1.x, face.p3.y - face.p1.y, face.p3.z - face.p1.z};
                    face.normal = normalize(cross(v13, v12));
                    face.dist = dot(face.normal, face.p1);
                    currentBrush.faces.push_back(face);
                }
            }
        } else if (inEntity) {
            // Propriedade: "chave" "valor"
            if (trimmed.starts_with("\"")) {
                auto firstQuote = trimmed.find('"');
                auto secondQuote = trimmed.find('"', firstQuote + 1);
                if (secondQuote != std::string_view::npos) {
                    std::string key = std::string(trimmed.substr(firstQuote + 1, secondQuote - firstQuote - 1));
                    auto thirdQuote = trimmed.find('"', secondQuote + 1);
                    auto fourthQuote = trimmed.find('"', thirdQuote + 1);
                    if (thirdQuote != std::string_view::npos && fourthQuote != std::string_view::npos) {
                        std::string value = std::string(trimmed.substr(thirdQuote + 1, fourthQuote - thirdQuote - 1));
                        currentEntity.properties[key] = value;
                    }
                }
            }
        }
    }

    int autoBoxIndex = 0;
    int autoRampIndex = 0;
    int autoCustomMeshIndex = 0;

    // Converter entidades parsed para o MapDefinition
    for (const auto& entity : entities) {
        auto itClass = entity.properties.find("classname");
        std::string classname = (itClass != entity.properties.end()) ? itClass->second : "";

        if (classname == "worldspawn") {
            if (auto it = entity.properties.find("map_name"); it != entity.properties.end()) {
                map.name = it->second;
            } else if (auto itMsg = entity.properties.find("message"); itMsg != entity.properties.end()) {
                map.name = itMsg->second;
            }

            for (const auto& [k, v] : entity.properties) {
                if (k != "classname" && k != "map_name" && k != "message") {
                    map.customProperties[k] = v;
                }
            }

            for (const auto& brush : entity.brushes) {
                if (brush.vertices.empty()) {
                    continue;
                }

                // Identificar limites da geometria
                physics::Vector3 tbMin = brush.vertices[0];
                physics::Vector3 tbMax = brush.vertices[0];
                for (const auto& v : brush.vertices) {
                    tbMin.x = std::min(tbMin.x, v.x);
                    tbMin.y = std::min(tbMin.y, v.y);
                    tbMin.z = std::min(tbMin.z, v.z);
                    tbMax.x = std::max(tbMax.x, v.x);
                    tbMax.y = std::max(tbMax.y, v.y);
                    tbMax.z = std::max(tbMax.z, v.z);
                }

                const std::string matName = brush.faces.empty() ? config.defaultTexture : brush.faces[0].texture;
                const physics::Vector3 col = brush.hasCustomColor ? brush.color : defaultColorForMaterial(matName);

                // Identifica se o brush possui plano inclinado típico de rampa
                bool hasSlopeFace = false;
                for (const auto& f : brush.faces) {
                    if (std::abs(f.normal.z) > 0.15F && std::abs(f.normal.z) < 0.95F) {
                        hasSlopeFace = true;
                        break;
                    }
                }
                const bool hasRampKeyword = (matName.find("Ramp") != std::string::npos || matName.find("ramp") != std::string::npos)
                    || (brush.name.find("ramp") != std::string::npos || brush.name.find("Ramp") != std::string::npos);

                const bool isRamp = hasRampKeyword || (brush.vertices.size() == 6 && hasSlopeFace);

                if (isRamp) {
                    StaticRamp ramp;
                    ramp.name = brush.name.empty() ? ("ramp_" + std::to_string(autoRampIndex++)) : brush.name;
                    ramp.materialName = matName;
                    ramp.red = col.x;
                    ramp.green = col.y;
                    ramp.blue = col.z;

                    // Converter todos os vértices para Nimbo e encontrar limites
                    float minX = 1e9F, maxX = -1e9F;
                    float minY = 1e9F, maxY = -1e9F;
                    float minZ = 1e9F, maxZ = -1e9F;
                    std::vector<physics::Vector3> nimboVerts;
                    nimboVerts.reserve(brush.vertices.size());
                    for (const auto& v : brush.vertices) {
                        auto nv = toNimboCoords(v, config.scale);
                        nimboVerts.push_back(nv);
                        minX = std::min(minX, nv.x);
                        maxX = std::max(maxX, nv.x);
                        minY = std::min(minY, nv.y);
                        maxY = std::max(maxY, nv.y);
                        minZ = std::min(minZ, nv.z);
                        maxZ = std::max(maxZ, nv.z);
                    }

                    const float height = maxY - minY;

                    // Encontra a direção de subida da rampa comparando a média dos vértices mais baixos e mais altos
                    physics::Vector3 lowSum{0.0F, 0.0F, 0.0F};
                    float lowCount = 0.0F;
                    physics::Vector3 highSum{0.0F, 0.0F, 0.0F};
                    float highCount = 0.0F;
                    const float yMid = (minY + maxY) * 0.5F;

                    for (const auto& nv : nimboVerts) {
                        if (nv.y <= yMid) {
                            lowSum.x += nv.x;
                            lowSum.z += nv.z;
                            lowCount += 1.0F;
                        } else {
                            highSum.x += nv.x;
                            highSum.z += nv.z;
                            highCount += 1.0F;
                        }
                    }

                    physics::Vector3 dir{0.0F, 0.0F, -1.0F};
                    if (lowCount > 0.0F && highCount > 0.0F) {
                        const float dx = (highSum.x / highCount) - (lowSum.x / lowCount);
                        const float dz = (highSum.z / highCount) - (lowSum.z / lowCount);
                        if (std::abs(dz) >= std::abs(dx)) {
                            dir = (dz < 0.0F) ? physics::Vector3{0.0F, 0.0F, -1.0F} : physics::Vector3{0.0F, 0.0F, 1.0F};
                        } else {
                            dir = (dx > 0.0F) ? physics::Vector3{1.0F, 0.0F, 0.0F} : physics::Vector3{-1.0F, 0.0F, 0.0F};
                        }
                    }

                    if (dir.z < 0.0F) {
                        // Subindo em -Z (norte)
                        ramp.baseCenter = {(minX + maxX) * 0.5F, minY, maxZ};
                        ramp.length = std::abs(maxZ - minZ);
                        ramp.width = std::abs(maxX - minX);
                    } else if (dir.z > 0.0F) {
                        // Subindo em +Z (sul)
                        ramp.baseCenter = {(minX + maxX) * 0.5F, minY, minZ};
                        ramp.length = std::abs(maxZ - minZ);
                        ramp.width = std::abs(maxX - minX);
                    } else if (dir.x > 0.0F) {
                        // Subindo em +X (leste)
                        ramp.baseCenter = {minX, minY, (minZ + maxZ) * 0.5F};
                        ramp.length = std::abs(maxX - minX);
                        ramp.width = std::abs(maxZ - minZ);
                    } else {
                        // Subindo em -X (oeste)
                        ramp.baseCenter = {maxX, minY, (minZ + maxZ) * 0.5F};
                        ramp.length = std::abs(maxX - minX);
                        ramp.width = std::abs(maxZ - minZ);
                    }

                    ramp.height = height;
                    ramp.direction = dir;

                    map.ramps.push_back(ramp);
                } else if (isAxisAlignedBox(brush)) {
                    StaticBox box;
                    box.name = brush.name.empty() ? ("box_" + std::to_string(autoBoxIndex++)) : brush.name;
                    box.materialName = matName;
                    box.red = col.x;
                    box.green = col.y;
                    box.blue = col.z;

                    const physics::Vector3 nCorner1 = toNimboCoords({tbMin.x, tbMin.y, tbMin.z}, config.scale);
                    const physics::Vector3 nCorner2 = toNimboCoords({tbMax.x, tbMax.y, tbMax.z}, config.scale);

                    const float minX = std::min(nCorner1.x, nCorner2.x);
                    const float maxX = std::max(nCorner1.x, nCorner2.x);
                    const float minY = std::min(nCorner1.y, nCorner2.y);
                    const float maxY = std::max(nCorner1.y, nCorner2.y);
                    const float minZ = std::min(nCorner1.z, nCorner2.z);
                    const float maxZ = std::max(nCorner1.z, nCorner2.z);

                    box.position = {
                        (minX + maxX) * 0.5F,
                        (minY + maxY) * 0.5F,
                        (minZ + maxZ) * 0.5F
                    };
                    box.halfExtent = {
                        (maxX - minX) * 0.5F,
                        (maxY - minY) * 0.5F,
                        (maxZ - minZ) * 0.5F
                    };
                    box.rotation = physics::Quaternion::identity();

                    map.staticBoxes.push_back(box);
                } else {
                    // Qualquer outra forma arbitrária desenhada no TrenchBroom (cortes, paredes inclinadas, prismas, cilindros, etc.)
                    const std::string customName = brush.name.empty() ? ("mesh_" + std::to_string(autoCustomMeshIndex++)) : brush.name;
                    auto mesh = triangulateBrush(brush, customName, matName, col, config.scale);
                    if (!mesh.vertices.empty() && !mesh.indices.empty()) {
                        map.customMeshes.push_back(std::move(mesh));
                    }
                }
            }
        } else if (classname == "func_ladder") {
            LadderDefinition ladder;
            ladder.name = entity.properties.contains("targetname") ? entity.properties.at("targetname") : "Ladder";
            ladder.materialName = entity.properties.contains("material") ? entity.properties.at("material") : "NimboLadderMaterial";

            if (entity.properties.contains("color")) {
                std::istringstream css(entity.properties.at("color"));
                css >> ladder.red >> ladder.green >> ladder.blue;
            } else {
                const auto col = defaultColorForMaterial(ladder.materialName);
                ladder.red = col.x;
                ladder.green = col.y;
                ladder.blue = col.z;
            }

            if (entity.properties.contains("outwardNormal")) {
                std::istringstream nss(entity.properties.at("outwardNormal"));
                nss >> ladder.outwardNormal.x >> ladder.outwardNormal.y >> ladder.outwardNormal.z;
            }

            if (!entity.brushes.empty() && !entity.brushes[0].vertices.empty()) {
                const auto& b = entity.brushes[0];
                physics::Vector3 tbMin = b.vertices[0];
                physics::Vector3 tbMax = b.vertices[0];
                for (const auto& v : b.vertices) {
                    tbMin.x = std::min(tbMin.x, v.x);
                    tbMin.y = std::min(tbMin.y, v.y);
                    tbMin.z = std::min(tbMin.z, v.z);
                    tbMax.x = std::max(tbMax.x, v.x);
                    tbMax.y = std::max(tbMax.y, v.y);
                    tbMax.z = std::max(tbMax.z, v.z);
                }

                const physics::Vector3 nCorner1 = toNimboCoords({tbMin.x, tbMin.y, tbMin.z}, config.scale);
                const physics::Vector3 nCorner2 = toNimboCoords({tbMax.x, tbMax.y, tbMax.z}, config.scale);

                const float minX = std::min(nCorner1.x, nCorner2.x);
                const float maxX = std::max(nCorner1.x, nCorner2.x);
                const float minY = std::min(nCorner1.y, nCorner2.y);
                const float maxY = std::max(nCorner1.y, nCorner2.y);
                const float minZ = std::min(nCorner1.z, nCorner2.z);
                const float maxZ = std::max(nCorner1.z, nCorner2.z);

                const float dx = maxX - minX;
                const float dz = maxZ - minZ;

                ladder.bottomCenter = {(minX + maxX) * 0.5F, minY, (minZ + maxZ) * 0.5F};
                ladder.height = maxY - minY;
                ladder.width = std::max(dx, dz);
                ladder.triggerDepth = std::min(dx, dz);
            }

            map.ladders.push_back(ladder);
        } else if (classname == "func_ramp") {
            StaticRamp ramp;
            ramp.name = entity.properties.contains("targetname") ? entity.properties.at("targetname") : "main-ramp";
            ramp.materialName = entity.properties.contains("material") ? entity.properties.at("material") : "NimboRampMaterial";

            if (entity.properties.contains("color")) {
                std::istringstream css(entity.properties.at("color"));
                css >> ramp.red >> ramp.green >> ramp.blue;
            } else {
                const auto col = defaultColorForMaterial(ramp.materialName);
                ramp.red = col.x;
                ramp.green = col.y;
                ramp.blue = col.z;
            }

            if (!entity.brushes.empty() && !entity.brushes[0].vertices.empty()) {
                const auto& b = entity.brushes[0];
                physics::Vector3 tbMin = b.vertices[0];
                physics::Vector3 tbMax = b.vertices[0];
                for (const auto& v : b.vertices) {
                    tbMin.x = std::min(tbMin.x, v.x);
                    tbMin.y = std::min(tbMin.y, v.y);
                    tbMin.z = std::min(tbMin.z, v.z);
                    tbMax.x = std::max(tbMax.x, v.x);
                    tbMax.y = std::max(tbMax.y, v.y);
                    tbMax.z = std::max(tbMax.z, v.z);
                }

                const physics::Vector3 nMin = toNimboCoords({tbMin.x, tbMax.y, tbMin.z}, config.scale);
                const physics::Vector3 nMax = toNimboCoords({tbMax.x, tbMin.y, tbMax.z}, config.scale);

                ramp.baseCenter = {
                    (nMin.x + nMax.x) * 0.5F,
                    std::min(nMin.y, nMax.y),
                    std::max(nMin.z, nMax.z)
                };
                ramp.width = std::abs(nMax.x - nMin.x);
                ramp.length = std::abs(nMax.z - nMin.z);
                ramp.height = std::abs(nMax.y - nMin.y);
                ramp.direction = {0.0F, 0.0F, -1.0F};
            }

            map.ramps.push_back(ramp);
        } else if (classname == "func_grass") {
            const std::string baseName = entity.properties.contains("targetname")
                ? entity.properties.at("targetname")
                : "grass_clearing";
            const std::string matOverride = entity.properties.contains("material")
                ? entity.properties.at("material")
                : "NimboGrassMaterial";

            for (std::size_t bi = 0; bi < entity.brushes.size(); ++bi) {
                const auto& b = entity.brushes[bi];
                if (b.vertices.empty()) continue;

                physics::Vector3 tbMin = b.vertices[0];
                physics::Vector3 tbMax = b.vertices[0];
                for (const auto& v : b.vertices) {
                    tbMin.x = std::min(tbMin.x, v.x);
                    tbMin.y = std::min(tbMin.y, v.y);
                    tbMin.z = std::min(tbMin.z, v.z);
                    tbMax.x = std::max(tbMax.x, v.x);
                    tbMax.y = std::max(tbMax.y, v.y);
                    tbMax.z = std::max(tbMax.z, v.z);
                }

                const physics::Vector3 nCorner1 = toNimboCoords({tbMin.x, tbMin.y, tbMin.z}, config.scale);
                const physics::Vector3 nCorner2 = toNimboCoords({tbMax.x, tbMax.y, tbMax.z}, config.scale);

                const float minX = std::min(nCorner1.x, nCorner2.x);
                const float maxX = std::max(nCorner1.x, nCorner2.x);
                const float minY = std::min(nCorner1.y, nCorner2.y);
                const float maxY = std::max(nCorner1.y, nCorner2.y);
                const float minZ = std::min(nCorner1.z, nCorner2.z);
                const float maxZ = std::max(nCorner1.z, nCorner2.z);

                StaticBox grassBox;
                grassBox.name = "grass_" + baseName + "_" + std::to_string(bi);
                grassBox.materialName = b.faces.empty() ? matOverride : b.faces[0].texture;
                if (grassBox.materialName.empty()) {
                    grassBox.materialName = "NimboGrassMaterial";
                }
                const auto col = defaultColorForMaterial(grassBox.materialName);
                grassBox.red = col.x;
                grassBox.green = col.y;
                grassBox.blue = col.z;
                grassBox.position = {(minX + maxX) * 0.5F, (minY + maxY) * 0.5F, (minZ + maxZ) * 0.5F};
                grassBox.halfExtent = {(maxX - minX) * 0.5F, (maxY - minY) * 0.5F, (maxZ - minZ) * 0.5F};
                grassBox.rotation = physics::Quaternion::identity();
                map.staticBoxes.push_back(grassBox);
            }
        } else {
            // Entidades de ponto
            EntitySpawnDefinition ent;
            ent.name = entity.properties.contains("targetname") ? entity.properties.at("targetname") : "Entity";

            if (classname == "info_player_start") {
                ent.type = "player_spawn";
            } else {
                ent.type = npcType(classname);
            }

            if (entity.properties.contains("origin")) {
                std::istringstream oss(entity.properties.at("origin"));
                physics::Vector3 tbOrigin{};
                if (oss >> tbOrigin.x >> tbOrigin.y >> tbOrigin.z) {
                    ent.position = toNimboCoords(tbOrigin, config.scale);
                }
            }

            for (const auto& [k, v] : entity.properties) {
                if (k != "classname" && k != "origin" && k != "targetname") {
                    ent.properties[k] = v;
                }
            }

            map.entities.push_back(ent);
        }
    }

    // Calcular bounds abrangendo caixas estáticas, malhas customizadas e rampas
    float minX = 1e9F, maxX = -1e9F;
    float minY = 1e9F, maxY = -1e9F;
    float minZ = 1e9F, maxZ = -1e9F;
    bool hasBounds = false;

    for (const auto& b : map.staticBoxes) {
        minX = std::min(minX, b.position.x - b.halfExtent.x);
        maxX = std::max(maxX, b.position.x + b.halfExtent.x);
        minY = std::min(minY, b.position.y - b.halfExtent.y);
        maxY = std::max(maxY, b.position.y + b.halfExtent.y);
        minZ = std::min(minZ, b.position.z - b.halfExtent.z);
        maxZ = std::max(maxZ, b.position.z + b.halfExtent.z);
        hasBounds = true;
    }

    for (const auto& m : map.customMeshes) {
        minX = std::min(minX, m.aabbMin.x);
        maxX = std::max(maxX, m.aabbMax.x);
        minY = std::min(minY, m.aabbMin.y);
        maxY = std::max(maxY, m.aabbMax.y);
        minZ = std::min(minZ, m.aabbMin.z);
        maxZ = std::max(maxZ, m.aabbMax.z);
        hasBounds = true;
    }

    for (const auto& r : map.ramps) {
        const float rExtent = std::max(r.width, r.length);
        minX = std::min(minX, r.baseCenter.x - rExtent);
        maxX = std::max(maxX, r.baseCenter.x + rExtent);
        minY = std::min(minY, r.baseCenter.y);
        maxY = std::max(maxY, r.baseCenter.y + r.height);
        minZ = std::min(minZ, r.baseCenter.z - rExtent);
        maxZ = std::max(maxZ, r.baseCenter.z + rExtent);
        hasBounds = true;
    }

    if (hasBounds) {
        map.bounds.minimum = {minX, minY, minZ};
        map.bounds.maximum = {maxX, std::max(maxY, 15.0F), maxZ};
    }

    return map;
}

} // namespace nimbo::world
