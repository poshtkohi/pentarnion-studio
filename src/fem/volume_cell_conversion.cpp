#include "volume_cell_conversion.hpp"

#include <algorithm>
#include <array>
#include <boost/multiprecision/cpp_int.hpp>
#include <cmath>
#include <map>
#include <set>

namespace penta::fem {
namespace {
using Exact = boost::multiprecision::cpp_rational;
using Point = std::array<Exact,3>;
using Face = std::vector<std::size_t>;
using Faces = std::vector<Face>;

Faces referenceFaces(std::size_t width) {
    if (width == 5) return {{0,1,2,3},{0,1,4},{1,2,4},{2,3,4},{3,0,4}};
    if (width == 6) return {{0,1,2},{3,4,5},{0,1,4,3},{1,2,5,4},{2,0,3,5}};
    if (width == 8) return {{0,1,2,3},{4,5,6,7},{0,1,5,4},{1,2,6,5},{2,3,7,6},{3,0,4,7}};
    throw VolumeCellError("Use five-node pyramids, six-node triangular prisms or eight-node hexahedra.");
}

Point difference(const Point& a, const Point& b) {
    return {a[0]-b[0],a[1]-b[1],a[2]-b[2]};
}

Point cross(const Point& a, const Point& b) {
    return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};
}

Exact dot(const Point& a, const Point& b) {
    return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];
}

int sign(const Exact& value) { return (value>0)-(value<0); }

Point faceNormal(const std::vector<Point>& points, const Face& ids) {
    const auto& origin=points[ids[0]];
    return cross(difference(points[ids[1]],origin),difference(points[ids[2]],origin));
}

struct SharedFace {
    int interiorSign;
    unsigned count = 1;
};

void checkFace(const std::vector<Point>& points, const Face& face, const Face& cell,
               std::map<Face,SharedFace>& shared) {
    const auto& origin=points[face[0]];
    const auto normal=faceNormal(points,face);
    if (normal==Point{}) throw VolumeCellError("A volume face has zero exact area.");
    for (std::size_t k=0;k<face.size();++k) {
        const auto& a=points[face[k]];
        const auto& b=points[face[(k+1)%face.size()]];
        const auto& c=points[face[(k+2)%face.size()]];
        if(dot(normal,difference(a,origin))!=0 ||
           dot(normal,cross(difference(b,a),difference(c,b)))<=0)
            throw VolumeCellError("Every volume face must be planar, strictly convex and in cyclic order.");
    }
    auto key=face;
    std::sort(key.begin(),key.end());
    const auto sharedNormal=faceNormal(points,key);
    int interior=0;
    for (const auto vertex:cell) {
        if(std::find(face.begin(),face.end(),vertex)!=face.end())continue;
        const auto side=sign(dot(sharedNormal,difference(points[vertex],points[key.front()])));
        if(!side||(interior&&side!=interior))
            throw VolumeCellError("A face does not support a strictly convex cell.");
        interior=side;
    }
    const auto [found,inserted]=shared.try_emplace(std::move(key),SharedFace{interior});
    if(!inserted&&(found->second.count++!=1||found->second.interiorSign==interior))
        throw VolumeCellError("A shared face must have at most two cells on opposite sides.");
}
}

VolumeCellMesh tetrahedralizeCells(std::span<const double> vertices, std::span<const double> cells,
                                  std::size_t cellWidth, const std::function<void(std::size_t)>& charge) {
    const auto faces=referenceFaces(cellWidth);
    if(vertices.size()%3||vertices.size()/3<cellWidth||vertices.size()/3>65'536||
       cells.empty()||cells.size()%cellWidth||cells.size()/cellWidth>16'384)
        throw VolumeCellError("Invalid or oversized three-dimensional vertex or cell arrays.");
    VolumeCellMesh result;
    const auto use=[&](std::size_t count) {
        if(charge)charge(count);
        result.work+=count;
    };
    use(vertices.size());
    std::vector<Point> points(vertices.size()/3);
    for(std::size_t i=0;i<vertices.size();++i) {
        if(!std::isfinite(vertices[i]))throw VolumeCellError("Mesh coordinates must be finite.");
        points[i/3][i%3]=Exact(vertices[i]);
    }
    std::map<Face,SharedFace> shared;
    std::set<Face> uniqueCells;
    for(std::size_t row=0;row<cells.size()/cellWidth;++row) {
        use(32*cellWidth*faces.size());
        Face cell(cellWidth);
        for(std::size_t k=0;k<cellWidth;++k) {
            const auto value=cells[row*cellWidth+k];
            if(!std::isfinite(value)||value<1||value>static_cast<double>(points.size())||value!=std::floor(value))
                throw VolumeCellError("Volume connectivity requires one-based integer vertex indices.");
            cell[k]=static_cast<std::size_t>(value)-1;
        }
        auto key=cell;
        std::sort(key.begin(),key.end());
        if(std::adjacent_find(key.begin(),key.end())!=key.end()||!uniqueCells.insert(key).second)
            throw VolumeCellError("A volume mesh cannot repeat corner indices or whole cells.");
        const auto root=key.front();
        Exact sixVolume=0;
        for(const auto& local:faces) {
            Face face;
            for(const auto index:local)face.push_back(cell[index]);
            checkFace(points,face,cell,shared);
            if(std::find(face.begin(),face.end(),root)!=face.end())continue;
            std::rotate(face.begin(),std::min_element(face.begin(),face.end()),face.end());
            const auto base=difference(points[face.front()],points[root]);
            for(std::size_t j=1;j+1<face.size();++j) {
                auto b=face[j],c=face[j+1];
                auto determinant=dot(base,cross(difference(points[b],points[root]),
                                               difference(points[c],points[root])));
                if(determinant==0)throw VolumeCellError("A volume-cell split produced a zero tetrahedron.");
                if(determinant<0){determinant=-determinant;std::swap(b,c);}
                sixVolume+=determinant;
                for(const auto id:{root,face.front(),b,c})result.tetrahedra.push_back(static_cast<double>(id+1));
                result.parent.push_back(static_cast<double>(row+1));
            }
        }
        const auto volume=Exact(sixVolume/6).convert_to<double>();
        if(!std::isfinite(volume)||!(volume>0))
            throw VolumeCellError("A positive exact cell volume must have a finite nonzero binary64 preview.");
        result.cellVolume.push_back(volume);
    }
    return result;
}
}
