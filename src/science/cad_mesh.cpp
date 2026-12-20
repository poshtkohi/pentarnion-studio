#include "cad_mesh.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <fstream>
#include <limits>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>
#include <utility>

namespace penta::cad {
namespace {

using Point = std::array<double, 3>;
using Ids = std::array<int, 4>;
using Face = std::array<int, 3>; // An edge has -1 in the last slot.
using Check = std::function<void()>;

struct Element {
    Ids nodes;
    int tag;
};

struct Input {
    std::vector<Point> points;
    std::vector<Element> cells, labels;
    std::map<std::array<int,2>,Point> midpoints;
};

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void poll(const Check& check, std::size_t i = 0) {
    if (check && i % 2048 == 0) check();
}

// The mesher writes one record per line. Truncated records must never
// consume fields from the following line.
class Reader {
    std::ifstream file;
    std::istringstream row;
public:
    explicit Reader(const std::filesystem::path& path) : file(path, std::ios::binary | std::ios::ate) {
        require(file.good(), "Could not open the generated mesh.");
        require(file.tellg() > 0 && file.tellg() <= 64 * 1024 * 1024,
                "The generated mesh is empty or exceeds 64 MiB.");
        file.seekg(0);
        row.imbue(std::locale::classic());
    }
    void next() {
        std::string line;
        require(bool(std::getline(file, line)) && line.size() <= 4096,
                "Truncated mesh or oversized mesh record.");
        row.clear();
        row.str(std::move(line));
    }
    template<class T> T read() {
        T value{};
        require(bool(row >> value), "Malformed mesh record.");
        return value;
    }
    void end() {
        row >> std::ws;
        require(row.eof(), "Unexpected trailing data in mesh record.");
    }
    void marker(const char* name) {
        next();
        require(read<std::string>() == name, "Unexpected mesh section.");
        end();
    }
    int count(int limit) {
        next();
        const int n = read<int>();
        require(n > 0 && n <= limit, "Mesh requires 1..200000 nodes and 1..300000 elements.");
        end();
        return n;
    }
    void finish() {
        file >> std::ws;
        require(file.eof() && !file.bad(), "Unexpected data after mesh elements.");
    }
};

Input parse(const std::filesystem::path& path, int dim, const Check& check) {
    Input raw;
    Reader in(path);
    in.marker("$MeshFormat");
    in.next();
    require(in.read<std::string>() == "2.2" && in.read<int>() == 0 && in.read<int>() == 8,
            "The geometry toolbox expects an ASCII MSH 2.2 mesh.");
    in.end();
    in.marker("$EndMeshFormat");
    in.marker("$Nodes");
    const int nodes = in.count(200000);
    std::map<int, int> indices;
    raw.points.resize(nodes);
    for (int i = 0; i < nodes; ++i) {
        poll(check, i);
        in.next();
        const int id = in.read<int>();
        require(id > 0 && indices.emplace(id, i).second, "Invalid or repeated mesh node ID.");
        for (double& x : raw.points[i]) {
            x = in.read<double>();
            require(std::isfinite(x), "Mesh coordinates must be finite.");
        }
        in.end();
    }
    in.marker("$EndNodes");
    in.marker("$Elements");
    const int count = in.count(300000);
    const int corners = dim == 3 ? 4 : 3;
    std::set<int> elements;
    for (int i = 0; i < count; ++i) {
        poll(check, i);
        in.next();
        const int id = in.read<int>(), type = in.read<int>(), tags = in.read<int>();
        require(id > 0 && elements.insert(id).second, "Invalid or repeated mesh element ID.");
        const int size=type==15 ? 1 : (type==1 || type==8) ? 2 :
                       (type==2 || type==9) ? 3 : (type==4 || type==11) ? 4 : 0;
        require(size && size<=corners, "Expected first-order or second-order simplex elements.");
        require(tags >= 2 && tags <= 32, "Mesh element has no geometric tag or too many tags.");
        in.read<int>(); // Physical groups are disabled. Use the elementary entity ID.
        Element element{{-1,-1,-1,-1}, in.read<int>()};
        require(element.tag > 0, "Geometric entity tags must be positive integers.");
        for (int j = 2; j < tags; ++j) in.read<int>();
        for (int j = 0; j < size; ++j) {
            const auto found = indices.find(in.read<int>());
            require(found != indices.end(), "Mesh element refers to an unknown node.");
            for (int k = 0; k < j; ++k)
                require(element.nodes[k] != found->second, "Mesh element contains a repeated node.");
            element.nodes[j] = found->second;
        }
        if (type==8 || type==9 || type==11) {
            // MSH 2.2 uses 01,12,20 for triangles, then 03,32,31 for tetrahedra.
            // Use vertex IDs rather than local slots so reorientation is harmless.
            constexpr int pairs[][2]={{0,1},{1,2},{2,0},{0,3},{3,2},{3,1}};
            for (int edge=0;edge<size*(size-1)/2;++edge) {
                auto it=indices.find(in.read<int>());
                require(it!=indices.end(),"Unknown second-order node.");
                int a=element.nodes[pairs[edge][0]], b=element.nodes[pairs[edge][1]];
                if (a>b) std::swap(a,b);
                const auto p=raw.points[it->second];
                auto [pos,fresh]=raw.midpoints.emplace(std::array{a,b},p);
                require(fresh || pos->second==p,"Inconsistent second-order edge coordinates.");
            }
        }
        in.end();
        if (size == corners) raw.cells.push_back(element);
        else if (dim != 4 && size == corners - 1) raw.labels.push_back(element);
    }
    in.marker("$EndElements");
    in.finish();
    require(!raw.cells.empty(), dim == 3 ? "Mesher produced no tetrahedra." : "Mesher produced no triangles.");
    return raw;
}

// Keep input order but remove CAD construction vertices unused by any cell.
void compact(Input& raw, Mesh& out, int dim, const Check& check) {
    std::vector<int> index(raw.points.size(), -1);
    for (const auto& c : raw.cells) for (int i : c.nodes) if (i >= 0) index[i] = 0;
    std::set<Point> positions;
    out.vertices.cols = dim == 2 ? 2 : 3;
    for (std::size_t i = 0; i < raw.points.size(); ++i) {
        poll(check, i);
        if (index[i] < 0) continue;
        auto p = raw.points[i];
        if (dim == 2) {
            require(std::abs(p[2]) <= 1e-12, "Planar meshes require geometry in the XY plane at z = 0.");
            p[2] = 0;
        }
        require(positions.insert(p).second, "Coincident mesh nodes. Fragment touching domains before meshing.");
        index[i] = static_cast<int>(out.vertices.rows++);
        raw.points[index[i]] = p;
        out.vertices.values.insert(out.vertices.values.end(), p.begin(), p.begin() + out.vertices.cols);
    }
    if (!raw.midpoints.empty()) {
        auto& table=out.midpoints;
        table.cols=out.vertices.cols+2;
        for (const auto& [e,p]:raw.midpoints) {
            const int a=index[e[0]],b=index[e[1]];
            if (a<0 || b<0) continue;
            require(dim!=2 || std::abs(p[2])<=1e-12,"Curved planar mesh must lie in the XY plane.");
            table.values.push_back(a+1);
            table.values.push_back(b+1);
            table.values.insert(table.values.end(),p.begin(),p.begin()+out.vertices.cols);
            ++table.rows;
        }
    }
    raw.points.resize(out.vertices.rows);
    for (auto list : {&raw.cells, &raw.labels})
        for (auto& element : *list) for (int& i : element.nodes) if (i >= 0) {
            require(index[i] >= 0, "Boundary element is disconnected from the domain.");
            i = index[i];
        }
}

// Normalize by the longest edge before computing orientation, the
// Jacobian determinant and the scale-invariant simplex mean ratio.
long double orient(Element& cell, const std::vector<Point>& points, int dim, Table& quality) {
    const int n = dim == 3 ? 4 : 3;
    auto& ids = cell.nodes;
    std::array<std::array<long double, 3>, 3> e{};
    long double longest2 = 0, sum2 = 0;
    for (int a = 0; a < n; ++a) for (int b = a + 1; b < n; ++b) {
        long double d2 = 0;
        for (int k = 0; k < 3; ++k) {
            const long double delta = static_cast<long double>(points[ids[b]][k]) - points[ids[a]][k];
            if (!a) e[b - 1][k] = delta;
            d2 += delta * delta;
        }
        sum2 += d2;
        longest2 = std::max(longest2, d2);
    }
    require(std::isfinite(sum2) && longest2 > 0, "Invalid mesh edge lengths.");
    const auto h = std::sqrt(longest2);
    for (auto& edge : e) for (auto& x : edge) x /= h;
    const auto& [u, v, w] = e;
    const auto x = u[1]*v[2] - u[2]*v[1], y = u[2]*v[0] - u[0]*v[2], z = u[0]*v[1] - u[1]*v[0];
    const auto det = dim == 3 ? x*w[0] + y*w[1] + z*w[2] : dim == 2 ? z : std::sqrt(x*x + y*y + z*z);
    const auto jacobian = std::abs(det) * longest2 * (dim == 3 ? h : 1);
    require(std::abs(det) > 64 * std::numeric_limits<double>::epsilon()
            && jacobian > std::numeric_limits<double>::min() && jacobian <= std::numeric_limits<double>::max(),
            "Degenerate, ill-conditioned or unrepresentable mesh cell.");
    if (det < 0) std::swap(ids[1], ids[2]);
    const auto q = (dim == 3 ? 12 * std::pow(std::abs(det) / 2, 2.L/3)
                             : 2 * std::sqrt(3.L) * std::abs(det)) / (sum2 / longest2);
    quality.values.push_back(static_cast<double>(std::min(1.L, q)));
    return jacobian / (dim == 3 ? 6 : 2);
}

// Group coincident facets by their sorted vertices. A negative owner denotes
// a mesher-supplied geometric tag. Nonnegative owners are adjacent cells.
struct Side {
    Face key;
    int owner;
    bool reversed;

    Side(int a, int b, int c, int owner) : key{a,b,c}, owner(owner), reversed(a > b) {
        if (c < 0) {
            if (reversed) std::swap(key[0], key[1]);
        } else {
            reversed ^= (a > c) != (b > c);
            std::sort(key.begin(), key.end());
        }
    }
    void emit(Table& output, int tag) const {
        output.values.push_back(1 + key[reversed ? 1 : 0]);
        output.values.push_back(1 + key[reversed ? 0 : 1]);
        if (key[2] >= 0) output.values.push_back(1 + key[2]);
        output.values.push_back(tag);
        ++output.rows;
    }
};

struct Neighbour {
    int other;
    bool flip;
};

// Each smooth or faceted sheet has opposite edge orientation on its two
// incident triangles. Do not attempt to orient through a material junction.
void orientSheets(std::vector<Element>& cells, const std::vector<std::vector<Neighbour>>& graph,
                  const Check& check) {
    std::vector<int> sign(cells.size());
    std::vector<int> queue;
    for (std::size_t i = 0; i < cells.size(); ++i) {
        if (sign[i]) continue;
        queue.clear();
        queue.push_back(static_cast<int>(i));
        sign[i] = 1;
        for (std::size_t head = 0; head < queue.size(); ++head) {
            poll(check, head);
            const int a = queue[head];
            if (sign[a] < 0) std::swap(cells[a].nodes[1], cells[a].nodes[2]);
            for (const auto& [b, flip] : graph[a]) {
                const int expected = flip ? -sign[a] : sign[a];
                if (!sign[b]) {
                    sign[b] = expected;
                    queue.push_back(b);
                } else require(sign[b] == expected, "Surface mesh has a nonorientable sheet.");
            }
        }
    }
}

void classify(Input& raw, Mesh& mesh, int dim, const Check& check) {
    std::vector<Side> sides;
    sides.reserve(raw.cells.size() * (dim == 3 ? 4 : 3) + raw.labels.size());
    for (const auto& label : raw.labels)
        sides.emplace_back(label.nodes[0], label.nodes[1], label.nodes[2], -label.tag);
    for (std::size_t i = 0; i < raw.cells.size(); ++i) {
        poll(check, i);
        const auto [a,b,c,d] = raw.cells[i].nodes;
        if (dim == 3) {
            sides.emplace_back(b,c,d,i);
            sides.emplace_back(a,d,c,i);
            sides.emplace_back(a,b,d,i);
            sides.emplace_back(a,c,b,i);
        } else {
            sides.emplace_back(a,b,-1,i);
            sides.emplace_back(b,c,-1,i);
            sides.emplace_back(c,a,-1,i);
        }
    }
    std::sort(sides.begin(), sides.end(), [](const Side& a, const Side& b) {
        return a.key == b.key ? a.owner < b.owner : a.key < b.key;
    });
    std::vector<std::vector<Neighbour>> graph(dim == 4 ? raw.cells.size() : 0);
    std::size_t groups = 0;
    for (std::size_t i = 0, end = 0; i < sides.size(); i = end) {
        poll(check, groups++);
        end = i + 1;
        while (end < sides.size() && sides[end].key == sides[i].key) ++end;
        const int tag = sides[i].owner < 0 ? -sides[i].owner : 0;
        const auto first = i + (tag ? 1 : 0);
        require(first < end && sides[first].owner >= 0, "Duplicate or detached mesh boundary element.");
        const auto& a = sides[first];
        const auto& b = sides[end - 1];
        if (dim == 4) {
            if (end - first == 2) {
                const bool flip = a.reversed == b.reversed;
                graph[a.owner].push_back({b.owner,flip});
                graph[b.owner].push_back({a.owner,flip});
            }
            continue;
        }
        require(end - first <= 2, "More than two cells share a mesh facet.");
        if (first + 1 == end) {
            require(tag > 0, "Missing exterior mesh boundary tag.");
            a.emit(mesh.boundary, tag);
        } else {
            require(a.reversed != b.reversed, "Duplicate or overlapping mesh cells share a facet.");
            if (raw.cells[a.owner].tag != raw.cells[b.owner].tag) {
                require(tag > 0, "Missing geometric tag on a mesh interface.");
                a.emit(mesh.interfaces, tag);
            }
        }
    }
    if (dim == 4) orientSheets(raw.cells, graph, check);
    else require(mesh.boundary.rows > 0, "Generated mesh has no exterior boundary.");
}

void checkExterior(const Mesh& mesh, int dim, const Check& check) {
    const auto& b = mesh.boundary;
    if (dim == 2) {
        std::vector<bool> incoming(mesh.vertices.rows), outgoing(mesh.vertices.rows);
        for (std::size_t i = 0; i < b.rows; ++i) {
            poll(check, i);
            const auto a = static_cast<int>(b.values[3*i]) - 1;
            const auto z = static_cast<int>(b.values[3*i + 1]) - 1;
            require(!outgoing[a] && !incoming[z], "Planar boundary is nonmanifold.");
            outgoing[a] = incoming[z] = true;
        }
        require(incoming == outgoing, "Planar boundary is open.");
    } else if (dim == 3) {
        // The oriented triangles incident on each exterior vertex must
        // form exactly one closed fan, including around holes and cavities.
        std::vector<std::vector<std::pair<int,int>>> links(mesh.vertices.rows);
        for (std::size_t i = 0; i < b.rows; ++i) {
            poll(check, i);
            auto node = [&](int n) { return static_cast<int>(b.values[4*i + n%3]) - 1; };
            for (int k = 0; k < 3; ++k) links[node(k)].emplace_back(node(k+1),node(k+2));
        }
        for (std::size_t i = 0; i < links.size(); ++i) {
            poll(check, i);
            auto& fan = links[i];
            if (fan.empty()) continue;
            std::sort(fan.begin(), fan.end());
            int vertex = fan.front().first;
            for (std::size_t j = 0; j < fan.size(); ++j) {
                const auto position = std::lower_bound(fan.begin(), fan.end(), std::pair{vertex,-1});
                require(position != fan.end() && position->first == vertex,
                        "Volume mesh has an open boundary edge.");
                require(position + 1 == fan.end() || (position + 1)->first != vertex,
                        "Volume mesh has a nonmanifold boundary edge.");
                vertex = position->second;
                require((vertex == fan.front().first) == (j + 1 == fan.size()),
                        "Volume mesh has disconnected boundary fans.");
            }
        }
    }
}

} // namespace

Mesh read_mesh(const std::filesystem::path& path, int dim, const std::function<void()>& check) {
    require(dim == 2 || dim == 3 || dim == 4, "Unknown mesh dimension.");
    poll(check);
    auto raw = parse(path, dim, check);
    Mesh mesh;
    compact(raw, mesh, dim, check);
    mesh.boundary.cols = mesh.interfaces.cols = dim == 3 ? 4 : 3;
    mesh.cells.cols = dim == 3 ? 4 : 3;
    mesh.regions.cols = mesh.quality.cols = 1;
    mesh.cells.rows = mesh.regions.rows = mesh.quality.rows = raw.cells.size();
    mesh.quality.values.reserve(raw.cells.size());
    long double measure = 0;
    {
        std::set<Ids> sheets;
        for (std::size_t i = 0; i < raw.cells.size(); ++i) {
            poll(check, i);
            auto& cell = raw.cells[i];
            if (dim == 4) {
                auto key = cell.nodes;
                std::sort(key.begin(), key.end());
                require(sheets.insert(key).second, "Duplicate surface triangle.");
            }
            measure += orient(cell, raw.points, dim, mesh.quality);
        }
    }
    require(std::isfinite(measure) && measure <= std::numeric_limits<double>::max(),
            "Mesh measure is not representable.");
    mesh.measure = static_cast<double>(measure);
    classify(raw, mesh, dim, check);
    checkExterior(mesh, dim, check);
    mesh.cells.values.reserve(mesh.cells.rows * mesh.cells.cols);
    mesh.regions.values.reserve(mesh.regions.rows);
    for (const auto& cell : raw.cells) {
        for (int i : cell.nodes) if (i >= 0) mesh.cells.values.push_back(1 + i);
        mesh.regions.values.push_back(cell.tag);
    }
    poll(check);
    return mesh;
}

} // namespace penta::cad
