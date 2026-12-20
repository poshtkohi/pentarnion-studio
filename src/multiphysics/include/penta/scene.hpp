#pragma once
#include <array>
#include <cstddef>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace penta::mp::scene {
// Straight P1 simplices. Indices are zero-based. Tags belong to the CAD
// model and must be preserved verbatim when making a named selection.
using Point=std::array<double,3>;
struct Mesh {
    int dimension=2;
    std::vector<Point> points;
    std::vector<std::array<std::size_t,4>> cells;
    std::vector<std::array<std::size_t,3>> faces;
    std::vector<int> regions,tags;
};
struct Field {
    std::string name,unit;
    std::vector<double> times;
    std::vector<std::vector<double>> values;
    std::vector<std::vector<Point>> vectors;
    bool displacement=false;
};
struct Pick {
    std::string kind;
    std::size_t index=0;
    int tag=0;
    Point point{},low{},high{};
    double value=0;
};
struct Summary {
    double minimum=0,maximum=0,integral=0,measure=0,mean=0;
};
inline constexpr std::size_t noIndex=std::size_t(-1);
struct Vertex {
    Point point{};
    double value=0;
    std::size_t index=noIndex;
};
struct Triangle {
    std::array<Vertex,3> nodes;
    std::size_t cell=noIndex,face=noIndex;
};
struct View {
    // 0,1,2 cut by x,y,z respectively. 3 cuts by scalar level.
    int cut=-1;
    double level=0;
    std::size_t frame=0;
    double deformation=0;
};
using Check=std::function<void()>;

// A display tessellation is independent of the analysis mesh. Triangles
// share vertices on smooth surfaces. Split the vertices at sharp creases.
// Edges are actual CAD boundaries, not triangle outlines. Zero-based indices.
struct Body {
    std::string name,material;
    int dimension=3;
    std::vector<Point> points;
    std::vector<std::array<std::size_t,3>> triangles;
    std::vector<std::array<std::size_t,2>> edges;
    // A curved surface may attain an extremum between display vertices.
    std::optional<std::array<double,6>> cadBounds{};
};
class BodyScene {
public:
    explicit BodyScene(std::vector<Body> bodies,const Check& check={});
    const std::vector<Body>& bodies() const noexcept {return bodies_;}
    // Omit the index for the bounds and view dimension of the whole scene.
    // A planar face tilted out of XY requires a rotatable 3D view too.
    std::pair<Point,Point> bounds(std::size_t index=noIndex) const;
    int dimension(std::size_t index=noIndex) const;
    const std::vector<Point>& normals(std::size_t index) const;
    std::array<int,3> colour(std::size_t index) const;
    // Return the foremost hit. Set only to the index of an isolated body.
    // The ray points away from the observer.
    std::optional<std::size_t> pick(Point origin,Point ray,std::size_t only=noIndex) const;
private:
    struct Data {
        Point low{},high{};
        int dimension=2;
        std::array<int,3> colour{};
        std::vector<Point> normals;
    };
    std::vector<Body> bodies_;
    std::vector<Data> data_;
    Point low_{},high_{};
    int dimension_=2;
};

// Geometry owns the mesh, boundary lookup and spatial search hierarchy.
class Geometry {
public:
    explicit Geometry(Mesh mesh,const Check& check={});
    const Mesh& mesh() const noexcept {return mesh_;}
    std::pair<Point,Point> bounds() const noexcept {return {low_,high_};}
    void validate(const Field&) const;
    Summary summary(std::span<const double> values,const Check& check={}) const;
    std::vector<Triangle> surface(const Field* field,View view={},const Check& check={}) const;
    // Direction points away from the observer. Pick the foremost triangle
    // including on a cross section. Use the physical reference mesh for
    // named selections, and the displayed geometry for probes.
    std::optional<Pick> pick(std::span<const Triangle>,Point origin,Point direction,
                             const std::string& kind) const;
    // Use a single frame for a streamline. For a time-dependent path
    // integrate from the first frame up to the selected frame.
    std::vector<Point> trace(const Field&,Point seed,std::size_t frame,bool path,
                             std::size_t steps=120,const Check& check={}) const;
    const std::vector<double>& quality() const noexcept {return qualities_;}
private:
    struct Branch {Point lo{},hi{}; std::size_t first,last,next;};
    Mesh mesh_;
    Point low_{},high_{};
    std::vector<std::size_t> owners_,order_;
    std::vector<Branch> branches_;
    std::vector<double> measures_,qualities_;
    void split(std::size_t first,std::size_t last,const Check&);
};
} // namespace penta::mp::scene
