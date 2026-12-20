#include "cad_backend.hpp"
#include "penta/geometry.hpp"
#include "penta/quadrature.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <map>
#include <stdexcept>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace penta::cad {
namespace {
namespace fs = std::filesystem;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

void checkTag(double value) {
    require(value >= 1 && value <= 2147483647 && std::floor(value) == value,
            "Mesh tags must be positive integers up to 2147483647.");
}

void checkGeometry(const Table& vertices, const std::array<std::size_t,4>& ids, std::size_t count) {
    // Script records can be edited or deserialised independently of the mesh generator.
    std::array<std::array<long double,3>,3> edges{};
    long double scale = 0;
    for (std::size_t i = 1; i < count; ++i) for (std::size_t j = 0; j < vertices.cols; ++j) {
        const auto x = static_cast<long double>(vertices.values[ids[i]*vertices.cols+j])
                     - vertices.values[ids[0]*vertices.cols+j];
        edges[i-1][j] = x;
        scale = std::max(scale, std::abs(x));
    }
    require(scale > 0 && std::isfinite(scale), "Invalid mesh element extent.");
    if (count == 2) return;
    for (auto& edge : edges) for (auto& x : edge) x /= scale;
    const auto& [a,b,c] = edges;
    const auto x = a[1]*b[2] - a[2]*b[1], y = a[2]*b[0] - a[0]*b[2], z = a[0]*b[1] - a[1]*b[0];
    const auto det = count == 4 ? x*c[0] + y*c[1] + z*c[2]
                     : vertices.cols == 2 ? z : std::sqrt(x*x + y*y + z*z);
    require(det > 64 * std::numeric_limits<double>::epsilon(),
            "Mesh has a degenerate or incorrectly oriented element.");
}

using EdgeMap=std::map<mp::EdgeKey,std::size_t>;

mp::EdgeKey key(std::size_t a,std::size_t b) {
    return {std::min(a,b),std::max(a,b)};
}

EdgeMap edgeMap(const Mesh& m) {
    EdgeMap edges;
    const auto& t=m.midpoints;
    if (t.rows) {
        require(t.cols==2+m.vertices.cols && t.rows<=100000 && t.values.size()==t.rows*t.cols,
                "Expected an edge table [a,b,x,y(,z)] with at most 100000 rows.");
        for (std::size_t i=0;i<t.rows;++i) {
            auto* p=&t.values[i*t.cols];
            require(p[0]>=1 && p[1]<=m.vertices.rows && p[0]<p[1] && std::floor(p[0])==p[0] &&
                    std::floor(p[1])==p[1],"Edge endpoints must be increasing one-based vertex IDs.");
            require(edges.emplace(mp::EdgeKey{std::size_t(p[0])-1,std::size_t(p[1])-1},i).second,
                    "Repeated curved mesh edge.");
            for (std::size_t k=2;k<t.cols;++k) require(std::isfinite(p[k]),"Nonfinite edge control.");
        }
    }
    return edges;
}

mp::Geometry geometry(const Mesh& m,std::size_t row,const EdgeMap& edges) {
    mp::Geometry g;
    g.order=2;
    g.dim=int(m.cells.cols)-1;
    const auto v=m.vertices.cols;
    auto node=[&](int j){return std::size_t(m.cells.values.at(row*m.cells.cols+j))-1;};
    int n=g.dim+1;
    for (int i=0;i<=g.dim;++i) {
        for (std::size_t k=0;k<v;++k) g.nodes[i][k]=m.vertices.values.at(node(i)*v+k);
        for (int j=i+1;j<=g.dim;++j,++n) {
            const auto it=edges.find(key(node(i),node(j)));
            require(it!=edges.end(),"Missing quadratic edge control point.");
            for (std::size_t k=0;k<v;++k) g.nodes[n][k]=m.midpoints.values.at(it->second*(v+2)+k+2);
        }
    }
    return g;
}

void writeGrid(const Mesh& m, std::ostream& out, const Check& check) {
    const auto edges=edgeMap(m);
    const bool curved=!edges.empty();
    const auto& v = m.vertices;
    const std::size_t n = m.cells.rows, b = m.boundary.rows, count = n + b + m.interfaces.rows;
    auto poll = [&](std::size_t i) { if (check && i % 2048 == 0) check(); };
    out.imbue(std::locale::classic());
    out << std::setprecision(std::numeric_limits<double>::max_digits10)
        << "# vtk DataFile Version 3.0\nPentarnion Studio CAD mesh\nASCII\n"
           "DATASET UNSTRUCTURED_GRID\nPOINTS " << v.rows+edges.size() << " double\n";
    for (std::size_t i = 0; i < v.rows; ++i) {
        poll(i);
        const auto* p = &v.values[i*v.cols];
        out << p[0] << ' ' << p[1] << ' ' << (v.cols == 3 ? p[2] : 0.) << '\n';
    }

    for (std::size_t i=0;i<m.midpoints.rows;++i) {
        poll(i);
        const auto* p=&m.midpoints.values[i*m.midpoints.cols+2];
        out<<p[0]<<' '<<p[1]<<' '<<(v.cols==3?p[2]:0.)<<'\n';
    }
    // VTK edge order differs from Gmsh on the last two tetrahedral edges.
    auto widthFor=[&](std::size_t corners) {
        return curved?corners*(corners+1)/2:corners;
    };
    out << "CELLS " << count << ' ' << count+n*widthFor(m.cells.cols)
                                  +(count-n)*widthFor(m.cells.cols-1) << '\n';
    for (const Table* table : {&m.cells, &m.boundary, &m.interfaces}) {
        const auto width = table == &m.cells ? table->cols : table->cols-1;
        for (std::size_t i = 0; i < table->rows; ++i) {
            poll(i);
            const auto node=[&](int j){return std::size_t(table->values[i*table->cols+j])-1;};
            out << widthFor(width);
            for (std::size_t j = 0; j < width; ++j) out << ' ' << node(int(j));
            if (curved) {
                constexpr int pairs[][2]={{0,1},{1,2},{2,0},{0,3},{1,3},{2,3}};
                for (std::size_t j=0;j<widthFor(width)-width;++j)
                    out<<' '<<v.rows+edges.at(key(node(pairs[j][0]),node(pairs[j][1])));
            }
            out << '\n';
        }
    }
    out << "CELL_TYPES " << count << '\n';
    for (std::size_t i = 0; i < count; ++i) {
        poll(i);
        const auto corners=i<n?m.cells.cols:m.cells.cols-1;
        out << (curved?(corners==4?24:corners==3?22:21):(corners==4?10:corners==3?5:3)) << '\n';
    }
    out << "CELL_DATA " << count << '\n';
    auto scalars = [&](const char* name,const Table& field,std::size_t start,bool integral) {
        out << "SCALARS " << name << (integral ? " int 1\n" : " double 1\n") << "LOOKUP_TABLE default\n";
        for (std::size_t i = 0; i < count; ++i) {
            poll(i);
            const double value = i >= start && i - start < field.rows
                               ? field.values[(i-start+1)*field.cols - 1] : 0;
            if (integral) out << static_cast<int>(value) << '\n';
            else out << value << '\n';
        }
    };
    scalars("region",m.regions,0,true);
    scalars("quality",m.quality,0,false);
    scalars("boundary",m.boundary,n,true);
    scalars("interface",m.interfaces,n+b,true);
}

} // namespace

void validate(const Mesh& mesh) {
    const auto& v = mesh.vertices;
    const auto& c = mesh.cells;
    const bool surface = v.cols == 3 && c.cols == 3;
    require((v.cols == 2 || v.cols == 3) && (surface || c.cols == v.cols+1)
            && v.rows >= c.cols && v.rows <= 200000 && c.rows > 0 && c.rows <= 300000
            && mesh.boundary.rows <= 300000 && mesh.interfaces.rows <= 300000
            && c.rows + mesh.boundary.rows + mesh.interfaces.rows <= 300000,
            "Expected a bounded CAD triangle or tetrahedron mesh.");
    require(mesh.regions.rows == c.rows && mesh.quality.rows == c.rows
            && mesh.regions.cols == 1 && mesh.quality.cols == 1
            && mesh.boundary.cols == c.cols && mesh.interfaces.cols == c.cols
            && (surface ? !mesh.boundary.rows && !mesh.interfaces.rows : mesh.boundary.rows > 0),
            "CAD mesh group or quality dimensions do not match the mesh cells.");
    for (const auto* t : {&v,&c,&mesh.boundary,&mesh.interfaces,&mesh.regions,&mesh.quality})
        require(t->values.size() == t->rows*t->cols,"Incomplete CAD mesh table.");
    for (double x : v.values) require(std::isfinite(x), "Mesh coordinates must be finite.");
    for (double tag : mesh.regions.values) checkTag(tag);
    for (double q : mesh.quality.values) require(q > 0 && q <= 1,"Cell quality must be in (0,1].");
    std::vector<bool> used(v.rows);
    for (const auto* t : {&c,&mesh.boundary,&mesh.interfaces}) {
        const auto count = t == &c ? c.cols : c.cols-1;
        for (std::size_t i = 0; i < t->rows; ++i) {
            const auto* row = &t->values[i*t->cols];
            std::array<std::size_t,4> ids{};
            for (std::size_t j = 0; j < count; ++j) {
                require(row[j] >= 1 && row[j] <= v.rows && std::floor(row[j]) == row[j],
                        "Mesh connectivity requires valid one-based vertex indices.");
                ids[j] = static_cast<std::size_t>(row[j])-1;
                for (std::size_t k = 0; k < j; ++k)
                    require(ids[k] != ids[j], "Repeated mesh vertex index.");
                if (t == &c) used[ids[j]] = true;
            }
            if (t != &c) checkTag(row[count]);
            checkGeometry(v,ids,count);
        }
    }
    require(std::find(used.begin(),used.end(),false) == used.end(),"CAD mesh has an unused vertex.");
    if (mesh.midpoints.rows) {
        const auto edges=edgeMap(mesh);
        std::vector<bool> seen(edges.size());
        for (std::size_t i=0;i<c.rows;++i) {
            const auto g=geometry(mesh,i,edges);
            mp::validateGeometry(g);
            const auto* p=&c.values[i*c.cols];
            for (std::size_t j=0;j<c.cols;++j) for (std::size_t k=0;k<j;++k)
                seen[edges.at(key(std::size_t(p[j])-1,std::size_t(p[k])-1))]=true;
        }
        require(std::find(seen.begin(),seen.end(),false)==seen.end(),"Unused curved mesh edge.");
    }
}

double curvedMeasure(const Mesh& mesh,const Check& check) {
    const auto edges=edgeMap(mesh);
    require(!edges.empty() && (mesh.cells.cols==3 || mesh.cells.cols==4) &&
            mesh.cells.rows<=300000,"Expected a quadratic CAD mesh.");
    const auto& rule=mp::quadrature(int(mesh.cells.cols)-1,mesh.vertices.cols==mesh.cells.cols?7:5);
    long double measure=0;
    for (std::size_t i=0;i<mesh.cells.rows;++i) {
        if (check && i%256==0) check();
        auto g=geometry(mesh,i,edges);
        for (const auto& q:rule) measure+=mp::mapGeometry(g,q.bary).measure*q.weight;
    }
    require(measure>0 && std::isfinite(double(measure)),"Invalid curved mesh measure.");
    return double(measure);
}

Table groups(const Mesh& mesh, const std::string& kind) {
    validate(mesh);
    require(kind == "region" || kind == "boundary" || kind == "interface",
            "Choose boundary, region or interface for mesh groups.");
    const auto& elements = kind == "region" ? mesh.cells : kind == "boundary" ? mesh.boundary : mesh.interfaces;
    const auto& vertices = mesh.vertices;
    const auto count = kind == "region" ? elements.cols : elements.cols-1;
    std::map<int,std::array<double,8>> rows;
    for (std::size_t i = 0; i < elements.rows; ++i) {
        const auto* element = &elements.values[i*elements.cols];
        const int tag = static_cast<int>(kind == "region" ? mesh.regions.values[i] : element[count]);
        auto& row = rows[tag];
        row[0] = tag;
        for (std::size_t j = 0; j < count; ++j) {
            const auto node = static_cast<std::size_t>(element[j])-1;
            for (std::size_t axis = 0; axis < vertices.cols; ++axis) {
                const auto x = vertices.values[node*vertices.cols+axis];
                if (row[1] == 0 && j == 0) row[2+axis] = row[5+axis] = x;
                else {
                    row[2+axis] = std::min(row[2+axis],x);
                    row[5+axis] = std::max(row[5+axis],x);
                }
            }
        }
        ++row[1];
    }
    Table result{rows.size(),8,{}};
    result.values.reserve(8*rows.size());
    for (const auto& [tag,row] : rows) result.values.insert(result.values.end(),row.begin(),row.end());
    return result;
}

void publish_file(const std::filesystem::path& path, const std::function<void(std::ostream&)>& write,
                  const Check& check) {
    if (check) check();
    require(!fs::exists(path) && !fs::is_symlink(path), "CAD export requires a new filename.");
    // Write on the target filesystem. Publish in one operation that refuses
    // replacement, even when another process creates the target during export.
    const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
    const auto stage = path.parent_path() / (".penta-export-" + std::to_string(nonce));
    const auto tmp = stage / "output.tmp";
    require(fs::create_directory(stage), "Could not stage the CAD export.");
    auto clean = [&] {
        std::error_code error;
        fs::remove(tmp,error);
        fs::remove(stage,error);
    };
    try {
        std::ofstream out(tmp,std::ios::binary);
        require(out.good(), "Could not create the CAD export.");
        write(out);
        out.close();
        require(out.good(), "Failed while writing the CAD export.");
        if (check) check();
#ifdef _WIN32
        require(MoveFileExW(tmp.c_str(),path.c_str(),MOVEFILE_WRITE_THROUGH) != 0,
                "Could not publish the CAD export. Choose a new filename in a writable directory.");
#else
        fs::create_hard_link(tmp,path);
#endif
    } catch (...) {
        clean();
        throw;
    }
    clean();
}

void export_mesh(const Mesh& mesh, const std::filesystem::path& path, const Check& check) {
    validate(mesh);
    require(path.extension() == ".vtk" || path.extension() == ".VTK",
            "Use a .vtk filename for mesh export.");
    publish_file(path,[&](std::ostream& out) { writeGrid(mesh,out,check); },check);
}

} // namespace penta::cad
