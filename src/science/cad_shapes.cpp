// OCCT's inline vector operations require these constants in strict C++ mode.
#if defined(_WIN32) && !defined(_USE_MATH_DEFINES)
#define _USE_MATH_DEFINES
#endif
#include "cad_shapes.hpp"

#include <BOPAlgo_Builder.hxx>
#include <BRepAdaptor_Surface.hxx>
#include <BRepAlgoAPI_Common.hxx>
#include <BRepAlgoAPI_Cut.hxx>
#include <BRepAlgoAPI_Fuse.hxx>
#include <BRepBndLib.hxx>
#include <BRepBuilderAPI_MakeEdge.hxx>
#include <BRepBuilderAPI_MakeFace.hxx>
#include <BRepBuilderAPI_MakePolygon.hxx>
#include <BRepBuilderAPI_MakeSolid.hxx>
#include <BRepBuilderAPI_MakeWire.hxx>
#include <BRepBuilderAPI_Sewing.hxx>
#include <BRepBuilderAPI_Transform.hxx>
#include <BRepCheck_Analyzer.hxx>
#include <BRepFilletAPI_MakeChamfer.hxx>
#include <BRepFilletAPI_MakeFillet.hxx>
#include <BRepGProp.hxx>
#include <BRepLib.hxx>
#include <BRepMesh_IncrementalMesh.hxx>
#include <Poly_PolygonOnTriangulation.hxx>
#include <Poly_Triangulation.hxx>
#include <BRepOffsetAPI_MakePipeShell.hxx>
#include <BRepOffsetAPI_ThruSections.hxx>
#include <BRepPrimAPI_MakeBox.hxx>
#include <BRepPrimAPI_MakeCone.hxx>
#include <BRepPrimAPI_MakeCylinder.hxx>
#include <BRepPrimAPI_MakePrism.hxx>
#include <BRepPrimAPI_MakeRevol.hxx>
#include <BRepPrimAPI_MakeSphere.hxx>
#include <BRepPrimAPI_MakeTorus.hxx>
#include <BRepTools.hxx>
#include <BRep_Builder.hxx>
#include <BRep_Tool.hxx>
#include <Bnd_Box.hxx>
#include <GProp_GProps.hxx>
#include <Precision.hxx>
#include <Standard_Failure.hxx>
#include <TopExp.hxx>
#include <TopExp_Explorer.hxx>
#include <TopTools_IndexedDataMapOfShapeListOfShape.hxx>
#include <TopTools_IndexedMapOfShape.hxx>
#include <TopoDS.hxx>
#include <TopoDS_Wire.hxx>
#include <TopoDS_Solid.hxx>
#include <TopoDS_Shell.hxx>
#include <TopoDS_Face.hxx>
#include <gp_Circ.hxx>
#include <gp_Elips.hxx>
#include <gp_Pln.hxx>

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <locale>
#include <mutex>
#include <numbers>
#include <sstream>
#include <stdexcept>
#include <type_traits>

namespace penta::cad {
namespace {

constexpr std::size_t maxBrep = 16 * 1024 * 1024;
constexpr std::size_t maxPoints = 4096;
constexpr double maxCoord = 1e12;

void require(bool ok, const char* message)
{
    if (!ok) throw std::runtime_error(message);
}

bool coordinate(double x)
{
    return std::isfinite(x) && std::abs(x) <= maxCoord;
}

// Serialize OCCT calls and translate its exception type at this boundary.
std::mutex occtMutex;
template<class F>
auto checked(F&& work)
{
    std::lock_guard lock(occtMutex);
    try {
        return work();
    } catch (const Standard_Failure& failure) {
        const char* message = failure.GetMessageString();
        throw std::runtime_error(std::string("OpenCASCADE: ") +
                                 (message && *message ? message : "geometry operation failed"));
    }
}

int dimension(const TopoDS_Shape& shape)
{
    require(!shape.IsNull() && TopExp_Explorer(shape, TopAbs_FACE).More(),
            "The CAD result has no faces or solids. Check overlap and input dimensions.");
    return TopExp_Explorer(shape, TopAbs_SOLID).More() ? 3 : 2;
}

void validate(const TopoDS_Shape& shape)
{
    if (dimension(shape) == 3) {
        require(!TopExp_Explorer(shape, TopAbs_FACE, TopAbs_SOLID).More(),
                "A solid model cannot contain detached faces.");
    }
    require(!TopExp_Explorer(shape, TopAbs_EDGE, TopAbs_FACE).More() &&
            !TopExp_Explorer(shape, TopAbs_VERTEX, TopAbs_EDGE).More(),
            "A CAD model cannot contain isolated edges or vertices.");
    require(BRepCheck_Analyzer(shape).IsValid(), "OpenCASCADE rejected an invalid CAD shape.");
}

Shape describe(const TopoDS_Shape& shape, int expected = 0)
{
    Shape out;
    out.dim = dimension(shape);
    require(expected == 0 || expected == out.dim,
            "The operation did not produce a region of the required dimension.");
    TopTools_IndexedMapOfShape vertices, edges, faces, solids;
    TopExp::MapShapes(shape, TopAbs_VERTEX, vertices);
    TopExp::MapShapes(shape, TopAbs_EDGE, edges);
    TopExp::MapShapes(shape, TopAbs_FACE, faces);
    TopExp::MapShapes(shape, TopAbs_SOLID, solids);
    out.vertices = vertices.Extent();
    out.edges = edges.Extent();
    out.faces = faces.Extent();
    out.solids = solids.Extent();
    require(out.faces <= 16384 && out.edges <= 65536 && out.vertices <= 65536 &&
            out.solids <= 4096, "The CAD model exceeds the topology limit.");
    validate(shape);

    Bnd_Box box;
    BRepBndLib::AddOptimal(shape, box, false, false);
    require(!box.IsVoid() && !box.IsOpen(), "The CAD region must be bounded.");
    auto& b = out.bounds;
    box.Get(b[0], b[1], b[2], b[3], b[4], b[5]);
    require(std::all_of(b.begin(), b.end(), coordinate),
            "CAD coordinates must be finite and within +/-1e12.");

    // Indexed maps identify a shared interface even if its two incident
    // domains use opposite orientations. Report its measure only once.
    for (int i = 1; i <= out.edges; ++i) {
        GProp_GProps props;
        BRepGProp::LinearProperties(edges(i), props);
        out.length += props.Mass();
    }
    for (int i = 1; i <= out.faces; ++i) {
        GProp_GProps props;
        BRepGProp::SurfaceProperties(faces(i), props, 1e-10);
        out.area += props.Mass();
    }
    for (int i = 1; i <= out.solids; ++i) {
        GProp_GProps props;
        BRepGProp::VolumeProperties(solids(i), props, 1e-10, true);
        require(props.Mass() > 0, "A CAD solid must have positive enclosed volume.");
        out.volume += props.Mass();
    }
    require(std::isfinite(out.length) && std::isfinite(out.area) && out.area > 0 &&
            std::isfinite(out.volume), "The CAD model has a degenerate or non-finite measure.");

    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    BRepTools::Write(shape, stream, false, false, TopTools_FormatVersion_VERSION_3);
    require(stream.good() && stream.view().size() <= maxBrep, "CAD BREP exceeds 16 MiB.");
    out.brep = std::move(stream).str();
    return out;
}

TopoDS_Shape decode(const std::string& text)
{
    require(!text.empty() && text.size() <= maxBrep &&
            text.substr(0, 512).find("CASCADE Topology V") != std::string::npos,
            "Expected a valid OpenCASCADE BREP of at most 16 MiB.");
    std::istringstream stream(text);
    stream.imbue(std::locale::classic());
    TopoDS_Shape shape;
    BRepTools::Read(shape, stream, BRep_Builder{});
    require(!stream.fail() && !shape.IsNull(), "Cannot read the CAD BREP.");
    validate(shape);
    return shape;
}

TopoDS_Wire polyline(const Table& points, bool closed)
{
    const std::size_t columns = closed ? 2 : 3;
    require(points.cols == columns && points.rows >= (closed ? 3u : 2u) &&
            points.rows <= maxPoints && points.rows * columns == points.values.size(),
            closed ? "A polygon requires 3 to 4096 rows of [x,y]."
                   : "A sweep path requires 2 to 4096 rows of [x,y,z].");
    require(std::all_of(points.values.begin(), points.values.end(), coordinate),
            "Coordinates must be finite and within +/-1e12.");
    const auto point = [&](std::size_t i) {
        const double* row = points.values.data() + columns * i;
        return gp_Pnt(row[0], row[1], closed ? 0 : row[2]);
    };
    std::size_t count = points.rows;
    if (point(0).IsEqual(point(count - 1), Precision::Confusion())) {
        require(closed, "A sweep needs an open path.");
        --count;
        require(count >= 3, "A polygon requires at least three distinct vertices.");
    }
    BRepBuilderAPI_MakePolygon wire;
    for (std::size_t i = 0; i < count; ++i) {
        require(i == 0 || !point(i).IsEqual(point(i - 1), Precision::Confusion()),
                "Consecutive CAD vertices must be distinct.");
        wire.Add(point(i));
    }
    if (closed) wire.Close();
    require(wire.IsDone(), "Cannot construct a wire through the given points.");
    return wire.Wire();
}

TopoDS_Wire singleProfile(const TopoDS_Shape& shape)
{
    TopTools_IndexedMapOfShape faces, wires;
    TopExp::MapShapes(shape, TopAbs_FACE, faces);
    TopExp::MapShapes(shape, TopAbs_WIRE, wires);
    require(faces.Extent() == 1 && wires.Extent() == 1,
            "Loft and sweep require a single face without holes in each profile.");
    return TopoDS::Wire(wires(1));
}

template<class Operation>
TopoDS_Shape combine(const TopoDS_Shape& a, const TopoDS_Shape& b)
{
    TopTools_ListOfShape objects, tools;
    objects.Append(a);
    tools.Append(b);
    Operation op;
    op.SetArguments(objects);
    op.SetTools(tools);
    op.SetRunParallel(false);
    op.SetNonDestructive(true);
    op.Build();
    require(op.IsDone() && !op.HasErrors(), "The OpenCASCADE Boolean operation failed.");
    const auto raw = op.Shape();
    if constexpr (std::is_same_v<Operation, BRepAlgoAPI_Fuse>) {
        // Fuse can leave internal partitions and coplanar faces. Unification
        // is optional, since joining edges at a periodic seam can invalidate
        // an otherwise correct Boolean result on a curved solid.
        try {
            op.SimplifyResult();
            const auto fused = op.Shape();
            if (!op.HasErrors() && !fused.IsNull() && BRepCheck_Analyzer(fused).IsValid())
                return fused;
        } catch (const Standard_Failure&) {
            // The unsimplified union will receive the same checks in describe.
        }
    }
    return raw;
}

template<class Builder>
Shape softenEdges(const TopoDS_Shape& shape, double amount)
{
    require(dimension(shape) == 3, "Fillets and chamfers require a solid.");
    TopTools_IndexedDataMapOfShapeListOfShape neighbours;
    TopExp::MapShapesAndUniqueAncestors(shape, TopAbs_EDGE, TopAbs_FACE, neighbours);
    Builder operation(shape);
    for (int i = 1; i <= neighbours.Extent(); ++i) {
        const auto& edge = TopoDS::Edge(neighbours.FindKey(i));
        const auto& faces = neighbours.FindFromIndex(i);
        // Exclude periodic seams, poles, smooth joins and nonmanifold junctions.
        if (faces.Extent() != 2 || BRep_Tool::Degenerated(edge)) continue;
        if (BRep_Tool::Continuity(edge, TopoDS::Face(faces.First()),
                                  TopoDS::Face(faces.Last())) != GeomAbs_C0) continue;
        if (!operation.Contour(edge)) operation.Add(amount, edge);
    }
    require(operation.NbContours() > 0, "The model has no eligible sharp edges.");
    operation.Build();
    require(operation.IsDone(), "OpenCASCADE could not finish these edges. Try a smaller size.");
    return describe(operation.Shape(), 3);
}

Shape booleanShape(const std::string& op, const TopoDS_Shape& a, const TopoDS_Shape& b)
{
    const int dim = dimension(a);
    require(dim == dimension(b), "Boolean operands must have the same dimension.");
    if (op == "cadunion") return describe(combine<BRepAlgoAPI_Fuse>(a, b), dim);
    if (op == "cadintersect") return describe(combine<BRepAlgoAPI_Common>(a, b), dim);
    if (op == "caddifference") return describe(combine<BRepAlgoAPI_Cut>(a, b), dim);

    // General Fuse retains both operands' partitions with shared topology.
    BOPAlgo_Builder split;
    split.SetRunParallel(false);
    split.SetNonDestructive(true);
    split.AddArgument(a);
    split.AddArgument(b);
    split.Perform();
    require(!split.HasErrors(), "OpenCASCADE could not partition the two regions.");
    return describe(split.Shape(), dim);
}

} // namespace

Shape construct(const std::string& op, const std::vector<double>& args,
                const std::vector<std::string>& inputs, const Table& points)
{
    return checked([&]() -> Shape {
        require(std::all_of(args.begin(), args.end(), coordinate),
                "CAD arguments must be finite and within +/-1e12.");
        const auto expect = [&](std::size_t scalars, std::size_t shapes = 0) {
            require(args.size() == scalars && inputs.size() == shapes,
                    "Wrong number of CAD parameters.");
            if (op != "cadpolygon" && op != "cadsweep") {
                require(!points.rows && !points.cols && points.values.empty(),
                        "Unexpected CAD point array.");
            }
        };
        const auto positive = [](double x) {
            require(x > Precision::Confusion(), "CAD lengths and radii must exceed 1e-7.");
            return x;
        };
        const auto origin = [&] { return gp_Pnt(args.at(0), args.at(1), args.at(2)); };
        const auto vector = [&](int i) {
            gp_Vec v(args.at(i), args.at(i + 1), args.at(i + 2));
            require(v.Magnitude() > Precision::Confusion(),
                    "The direction or extrusion vector must be nonzero.");
            return v;
        };
        if (op == "cadrectangle") {
            expect(4);
            const double x = args[0], y = args[1];
            const double x1 = x + positive(args[2]), y1 = y + positive(args[3]);
            return describe(BRepBuilderAPI_MakeFace(gp_Pln(gp::XOY()), x, x1, y, y1).Face(), 2);
        }
        if (op == "caddisk" || op == "cadellipse") {
            expect(op == "caddisk" ? 3 : 4);
            const gp_Pnt center(args[0], args[1], 0);
            const double rx = positive(args[2]), ry = op == "caddisk" ? rx : positive(args[3]);
            const gp_Ax2 frame(center, gp::DZ(), rx >= ry ? gp::DX() : gp::DY());
            const auto edge = rx == ry
                ? BRepBuilderAPI_MakeEdge(gp_Circ(frame, rx)).Edge()
                : BRepBuilderAPI_MakeEdge(gp_Elips(frame, std::max(rx, ry), std::min(rx, ry))).Edge();
            return describe(BRepBuilderAPI_MakeFace(BRepBuilderAPI_MakeWire(edge).Wire(), true).Face(), 2);
        }
        if (op == "cadpolygon") {
            expect(0);
            return describe(BRepBuilderAPI_MakeFace(polyline(points, true), true).Face(), 2);
        }
        if (op == "cadbox") {
            expect(6);
            return describe(BRepPrimAPI_MakeBox(origin(), positive(args[3]),
                            positive(args[4]), positive(args[5])).Shape(), 3);
        }
        if (op == "cadsphere") {
            expect(4);
            return describe(BRepPrimAPI_MakeSphere(origin(), positive(args[3])).Shape(), 3);
        }
        if (op == "cadcylinder") {
            expect(5);
            return describe(BRepPrimAPI_MakeCylinder(gp_Ax2(origin(), gp::DZ()),
                            positive(args[3]), positive(args[4])).Shape(), 3);
        }
        if (op == "cadcone") {
            expect(6);
            const double r0 = args[3], r1 = args[4];
            require(r0 >= 0 && r1 >= 0 && std::abs(r0 - r1) > Precision::Confusion(),
                    "Cone radii must be nonnegative and distinct. Use cadcylinder for equal radii.");
            return describe(BRepPrimAPI_MakeCone(gp_Ax2(origin(), gp::DZ()),
                            r0, r1, positive(args[5])).Shape(), 3);
        }
        if (op == "cadtorus") {
            expect(5);
            const double major = positive(args[3]), minor = positive(args[4]);
            require(major - minor > Precision::Confusion(), "Torus major radius must exceed minor radius.");
            return describe(BRepPrimAPI_MakeTorus(gp_Ax2(origin(), gp::DZ()), major, minor).Shape(), 3);
        }
        if (op == "cadunion" || op == "cadintersect" || op == "caddifference" || op == "cadfragment") {
            expect(0, 2);
            return booleanShape(op, decode(inputs[0]), decode(inputs[1]));
        }
        if (op == "cadtranslate" || op == "cadrotate" || op == "cadscale" || op == "cadmirror") {
            gp_Trsf transform;
            if (op == "cadtranslate") {
                expect(3, 1);
                transform.SetTranslation(gp_Vec(args[0], args[1], args[2]));
            } else if (op == "cadrotate") {
                expect(7, 1);
                transform.SetRotation(gp_Ax1(origin(), gp_Dir(vector(3))), args[6]);
            } else if (op == "cadscale") {
                expect(1, 1);
                transform.SetScale(gp::Origin(), positive(args[0]));
            } else {
                expect(6, 1);
                transform.SetMirror(gp_Ax2(origin(), gp_Dir(vector(3))));
            }
            const auto shape = decode(inputs[0]);
            return describe(BRepBuilderAPI_Transform(shape, transform, true).Shape(), dimension(shape));
        }
        if (op == "cadextrude" || op == "cadrevolve") {
            expect(op == "cadextrude" ? 3 : 7, 1);
            const auto profile = decode(inputs[0]);
            require(dimension(profile) == 2, "Extrusion and revolution require a face profile.");
            if (op == "cadextrude")
                return describe(BRepPrimAPI_MakePrism(profile, vector(0), true).Shape(), 3);

            const double angle = args[6];
            require(std::abs(angle) > Precision::Angular() && std::abs(angle) <= 2 * std::numbers::pi,
                    "A revolution angle must have magnitude in (0, 2*pi] radians.");
            const gp_Ax1 axis(origin(), gp_Dir(vector(3)));
            return describe(BRepPrimAPI_MakeRevol(profile, axis, angle, true).Shape(), 3);
        }
        if (op == "cadloft") {
            expect(0, 2);
            BRepOffsetAPI_ThruSections loft(true, true);
            for (const auto& text : inputs) loft.AddWire(singleProfile(decode(text)));
            loft.Build();
            require(loft.IsDone(), "The loft needs two compatible, separated profiles.");
            return describe(loft.Shape(), 3);
        }
        if (op == "cadsweep") {
            expect(0, 1);
            const auto sheet = decode(inputs[0]);
            const auto profile = singleProfile(sheet);
            const auto path = polyline(points, false);
            const gp_Pnt start(points.values[0], points.values[1], points.values[2]);
            const BRepAdaptor_Surface surface(TopoDS::Face(TopExp_Explorer(sheet, TopAbs_FACE).Current()));
            require(surface.GetType() == GeomAbs_Plane &&
                    surface.Plane().Distance(start) <= Precision::Confusion(),
                    "A sweep requires a planar profile through the first path point.");
            BRepOffsetAPI_MakePipeShell sweep(path);
            sweep.SetTransitionMode(BRepBuilderAPI_RightCorner);
            sweep.Add(profile);
            sweep.Build();
            require(sweep.IsDone() && sweep.MakeSolid(),
                    "Cannot sweep this profile along the path. Check its starting plane and bends.");
            return describe(sweep.Shape(), 3);
        }
        if (op == "cadfillet" || op == "cadchamfer") {
            expect(1, 1);
            const auto shape = decode(inputs[0]);
            const auto amount = positive(args[0]);
            return op == "cadfillet"
                ? softenEdges<BRepFilletAPI_MakeFillet>(shape, amount)
                : softenEdges<BRepFilletAPI_MakeChamfer>(shape, amount);
        }
        if (op == "cadsew") {
            expect(1, 1);
            const auto sheet = decode(inputs[0]);
            require(dimension(sheet) == 2, "Sewing requires a set of faces.");
            require(args[0] >= Precision::Confusion(), "Sewing tolerance must be at least 1e-7.");
            BRepBuilderAPI_Sewing sew(args[0]);
            sew.Add(sheet);
            sew.Perform();
            const auto& result = sew.SewedShape();
            require(!result.IsNull() && sew.NbFreeEdges() == 0 && sew.NbMultipleEdges() == 0 &&
                    sew.NbDeletedFaces() == 0,
                    "Sewing left free edges, nonmanifold edges or lost faces.");
            TopTools_IndexedMapOfShape shells;
            TopExp::MapShapes(result, TopAbs_SHELL, shells);
            require(shells.Extent() == 1 && BRep_Tool::IsClosed(shells(1)) &&
                    !TopExp_Explorer(result, TopAbs_FACE, TopAbs_SHELL).More(),
                    "Sewing must form one closed shell without detached faces.");
            auto solid = BRepBuilderAPI_MakeSolid(TopoDS::Shell(shells(1))).Solid();
            require(BRepLib::OrientClosedSolid(solid), "The sewn solid is not orientable.");
            return describe(solid, 3);
        }
        throw std::runtime_error("Unknown CAD operation: " + op);
    });
}

Preview tessellate(const std::string& brep)
{
    return checked([&] {
        const auto shape = decode(brep);
        Bnd_Box bounds;
        BRepBndLib::AddOptimal(shape, bounds, false, false);
        require(!bounds.IsVoid() && !bounds.IsOpen(), "CAD preview requires a bounded shape.");
        const double diagonal = std::sqrt(bounds.SquareExtent());
        require(std::isfinite(diagonal) && diagonal > 0, "Invalid CAD preview bounds.");

        // Approximate only the trimmed display faces. The angular limit also
        // resolves small radii (e.g. a narrow bore in a much larger plate).
        const double chord = std::max(2 * Precision::Confusion(), diagonal / 1200);
        BRepMesh_IncrementalMesh display(shape, chord, false, 0.14, false);
        require(display.IsDone(), "OpenCASCADE could not triangulate the CAD preview.");

        Preview result;
        TopTools_IndexedMapOfShape solids, faces, edges;
        TopExp::MapShapes(shape, TopAbs_SOLID, solids);
        const auto emitFaces = [&](const TopoDS_Shape& body, int solid) {
            for (TopExp_Explorer it(body, TopAbs_FACE); it.More(); it.Next()) {
                const auto& face = TopoDS::Face(it.Current());
                if (faces.Contains(face)) continue; // shared partition interface
                const int id = faces.Add(face);
                TopLoc_Location location;
                const auto& mesh = BRep_Tool::Triangulation(face, location);
                require(!mesh.IsNull() && mesh->NbTriangles() > 0, "CAD face has no display tessellation.");
                const auto offset = result.points.size();
                require(offset + mesh->NbNodes() <= Preview::limit &&
                        result.triangles.size() + mesh->NbTriangles() <= Preview::limit,
                        "CAD preview exceeds the display geometry limit.");
                for (int n = 1; n <= mesh->NbNodes(); ++n) {
                    const auto p = mesh->Node(n).Transformed(location.Transformation());
                    require(coordinate(p.X()) && coordinate(p.Y()) && coordinate(p.Z()),
                            "Invalid CAD preview point.");
                    result.points.push_back({p.X(),p.Y(),p.Z()});
                }
                const auto index = [&](int n) {
                    require(n > 0 && n <= mesh->NbNodes(), "CAD preview vertex out of range.");
                    return offset + std::size_t(n-1);
                };
                const auto start = result.triangles.size();
                for (int n = 1; n <= mesh->NbTriangles(); ++n) {
                    int a,b,c;
                    mesh->Triangle(n).Get(a,b,c);
                    if (face.Orientation() == TopAbs_REVERSED) std::swap(b,c);
                    const std::array ids{index(a), index(b), index(c)};
                    // A periodic surface can repeat a node at its pole.
                    const gp_Vec ab(mesh->Node(a),mesh->Node(b)), ac(mesh->Node(a),mesh->Node(c));
                    const auto scale = std::max(ab.SquareMagnitude(),ac.SquareMagnitude());
                    if (ab.Crossed(ac).SquareMagnitude() <= 1e-24 * scale * scale) continue;
                    result.triangles.push_back(ids);
                    result.parts.push_back(solid ? solid : id);
                }
                require(result.triangles.size() != start, "CAD face has no usable display triangles.");

                // Draw actual model edges only. Hide triangulation diagonals,
                // parametric seams and collapsed edges at periodic poles.
                for (TopExp_Explorer side(face, TopAbs_EDGE); side.More(); side.Next()) {
                    const auto& edge = TopoDS::Edge(side.Current());
                    if (edges.Contains(edge) || BRep_Tool::Degenerated(edge) ||
                        BRep_Tool::IsClosed(edge,face)) continue;
                    const auto& line = BRep_Tool::PolygonOnTriangulation(edge,mesh,location);
                    if (line.IsNull()) continue;
                    edges.Add(edge);
                    require(result.edges.size()+line->NbNodes()-1 <= Preview::limit,
                            "CAD preview exceeds the display edge limit.");
                    for (int n = 2; n <= line->NbNodes(); ++n) {
                        const auto a = index(line->Node(n-1)), b = index(line->Node(n));
                        if (result.points[a] != result.points[b]) result.edges.push_back({a,b});
                    }
                }
            }
        };
        if (solids.IsEmpty()) emitFaces(shape,0);
        for (int i=1; i<=solids.Extent(); ++i) emitFaces(solids(i),i);
        require(!result.triangles.empty(), "Empty CAD preview.");
        return result;
    });
}

Shape read_file(const std::string& path)
{
    return checked([&] {
        const auto file = std::filesystem::path(std::u8string(path.begin(), path.end()));
        require(std::filesystem::is_regular_file(file), "Expected a regular BREP input file.");
        const auto bytes = std::filesystem::file_size(file);
        require(bytes > 0 && bytes <= maxBrep, "Expected a nonempty BREP file of at most 16 MiB.");
        std::ifstream input(file, std::ios::binary);
        std::string text(static_cast<std::size_t>(bytes), '\0');
        require(static_cast<bool>(input.read(text.data(), static_cast<std::streamsize>(bytes))),
                "Cannot read the BREP file.");
        return describe(decode(text));
    });
}

void write_file(const std::string& brep, const std::string& path)
{
    checked([&] {
        const auto data = describe(decode(brep)).brep;
        std::ofstream output(std::filesystem::path(std::u8string(path.begin(), path.end())), std::ios::binary | std::ios::trunc);
        output.write(data.data(), static_cast<std::streamsize>(data.size()));
        output.close();
        require(static_cast<bool>(output), "Cannot write the BREP file.");
    });
}

} // namespace penta::cad
