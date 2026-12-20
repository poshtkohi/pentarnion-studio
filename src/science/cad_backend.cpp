#include "cad_backend.hpp"
#include "cad_process.hpp"

#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

namespace penta::cad {
namespace {
namespace fs=std::filesystem;
using detail::Job;
using nlohmann::json;

void require(bool ok,const std::string& message) {
    if (!ok) throw std::runtime_error(message);
}
std::string load(const fs::path& path,std::size_t limit) {
    std::ifstream stream(path,std::ios::binary|std::ios::ate);
    require(stream && stream.tellg()>0 && std::uint64_t(stream.tellg())<=limit,
            "CAD file is missing, empty or exceeds its size limit.");
    std::string data(std::size_t(stream.tellg()),'\0');
    stream.seekg(0);
    require(bool(stream.read(data.data(),data.size())),"Cannot read CAD data.");
    return data;
}
void save(const fs::path& path,const std::string& data) {
    std::ofstream file(path,std::ios::binary);
    file<<data;
    file.close();
    require(bool(file),"Cannot stage CAD data.");
}
std::string extension(const fs::path& path) {
    auto key=path.extension().string();
    for(auto& c:key) if(c>='A' && c<='Z') c+='a'-'A';
    if(key==".stp") key=".step";
    if(key==".igs") key=".iges";
    require(key==".step" || key==".iges" || key==".brep","Use .brep, .step, .stp, .iges or .igs.");
    return key;
}
Shape invoke(const Job& job,const json& request,const Check& check) {
    save(job.dir/"request.json",request.dump());
    job.run(false,check);
    const auto info=json::parse(load(job.dir/"shape.json",4096));
    Shape s;
    s.dim=info.at("dimension");
    s.area=info.at("area");
    s.length=info.at("length");
    s.volume=info.at("volume");
    s.vertices=info.at("vertices");
    s.faces=info.at("faces");
    s.edges=info.at("edges");
    s.solids=info.at("solids");
    s.bounds=info.at("bounds").get<std::array<double,6>>();
    s.brep=load(job.dir/"model.brep",16*1024*1024);
    return s;
}
Shape normalize(const Job& job,const std::string& brep,const Check& check) {
    save(job.dir/"input.brep",brep);
    return invoke(job,{{"op","read"}},check);
}

// Only fixed basenames with a whitelisted extension reach the Gmsh parser.
// In particular a user path is never embedded in a .geo program.
void exchange(const Job& job,const std::string& from,const std::string& to,const Check& check) {
    save(job.dir/"model.geo","SetFactory(\"OpenCASCADE\");\nMerge \""+from+"\";\nSave \""+to+"\";\n");
    job.run(true,check);
    require(fs::is_regular_file(job.dir/to),"OpenCASCADE could not convert the requested CAD file.");
}

void remap(Table& values,const Table& mapping,const std::string& label) {
    if (!mapping.rows && !mapping.cols) return;
    require(mapping.cols==2 && mapping.rows>0 && mapping.rows<=65536 &&
            mapping.values.size()==2*mapping.rows,label+" requires [source,target] rows.");
    std::map<double,double> tags;
    std::set<double> used;
    for(double id:mapping.values)
        require(id>=1 && id<=2147483647 && std::floor(id)==id,label+" IDs must be positive 32-bit integers.");
    for(std::size_t n=0;n<mapping.rows;++n)
        require(tags.emplace(mapping.values[n*2],mapping.values[n*2+1]).second,label+" contains a duplicate source ID.");
    for(std::size_t n=0;n<values.rows;++n) {
        auto& tag=values.values[(n+1)*values.cols-1];
        if(auto it=tags.find(tag);it!=tags.end()) { used.insert(tag); tag=it->second; }
    }
    require(used.size()==tags.size(),label+" references a missing group. Inspect cadgroups on the original mesh.");
}

std::string meshProgram(const Shape& s,int dim,const Settings& opts) {
    require(opts.geometryOrder==1 || opts.geometryOrder==2,"Choose geometry_order=1 or 2.");
    const double h=opts.size;
    const auto& box=opts.refinement;
    const double minH=box.empty()?h:box.back();
    require(h>1.e-7 && h<=1.e12 && std::isfinite(h),"Target size must be finite and in (1e-7,1e12].");
    require(box.empty() || (box.size()==7 && std::all_of(box.begin(),box.end(),[](double x){
             return std::isfinite(x) && std::abs(x)<=1.e12; }) &&
             box[0]<box[3] && box[1]<box[4] && box[2]<box[5] && minH>1.e-7 && minH<h),
            "refine_box requires ordered [xmin,ymin,zmin,xmax,ymax,zmax,local_h] with 1e-7 < local_h < h.");
    // Reject clearly impossible grids before starting a bounded worker. This
    // estimate is conservative. Actual counts are checked on reading MSH.
    double area=s.area,volume=s.volume;
    if(!box.empty()) {
        double local=1;
        for(int i=0;i<3;++i) {
            require(box[i]<=s.bounds[i+3]+1e-7 && box[i+3]>=s.bounds[i]-1e-7,
                    "The refinement box does not intersect the model bounds.");
            if (i<2 || dim==3) local*=std::min(box[i+3],s.bounds[i+3])-std::max(box[i],s.bounds[i]);
        }
        if(dim==3) volume+=std::max(0.,local)*(std::pow(h/minH,3)-1);
        if(dim==2) area+=std::max(0.,local)*(std::pow(h/minH,2)-1);
    }
    require(area/(h*h)<200000 && (dim!=3 || volume/(h*h*h)<75000) && s.length/minH<500000,
            "Requested mesh is too fine for the geometry budget. Increase h or reduce refinement.");
    std::ostringstream geo;
    geo.imbue(std::locale::classic());
    geo<<std::setprecision(17)
       <<"SetFactory(\"OpenCASCADE\");\nMerge \"model.brep\";\n"
       <<"Mesh.MshFileVersion=2.2;\nMesh.Binary=0;\nMesh.ElementOrder="<<opts.geometryOrder<<";\nMesh.SaveAll=1;\n"
       <<(opts.geometryOrder==2?"Mesh.SecondOrderLinear=0;\n":"")
       <<"Mesh.MeshSizeExtendFromBoundary=0;\nMesh.MeshSizeFromPoints=0;\n"
       <<"Mesh.MeshSizeFromCurvature=0;\nMesh.MeshSizeMin="<<minH<<";\nMesh.MeshSizeMax="<<h<<";\n"
       <<"Mesh.Optimize="<<(opts.optimize?1:0)<<";\n";
    if(!box.empty()) {
        geo<<"Field[1]=Box;\nField[1].VIn="<<minH<<";\nField[1].VOut="<<h<<";\n";
        int n=0;
        for(const auto* field:{"XMin","YMin","ZMin","XMax","YMax","ZMax"})
            geo<<"Field[1]."<<field<<"="<<box[n++]<<";\n";
        geo<<"Background Field=1;\n";
    }
    geo<<"Mesh "<<(dim==3?3:2)<<";\nSave \"mesh.msh\";\n";
    return geo.str();
}
} // namespace

Shape model(const std::string& op,const std::vector<double>& args,const std::vector<std::string>& inputs,
            const Table& points,const Check& check) {
    require(points.rows<=4096 && points.cols<=3,"The CAD point matrix exceeds 4096 rows or 3 columns.");
    Job job;
    return invoke(job,{{"op",op},{"args",args},{"inputs",inputs},{"rows",points.rows},
                       {"cols",points.cols},{"points",points.values}},check);
}

Preview preview(const std::string& brep,const Check& check) {
    const Check poll=check?check:Check([]{});
    poll();
    require(!brep.empty() && brep.size()<=16*1024*1024,"Expected a preview BREP of at most 16 MiB.");
    Job job;
    save(job.dir/"input.brep",brep);
    save(job.dir/"request.json",R"({"op":"preview"})");
    job.run(false,poll);

    std::ifstream input(job.dir/"preview.bin",std::ios::binary);
    auto read=[&](auto& data) {
        if (data.empty()) return;
        poll();
        require(bool(input.read(reinterpret_cast<char*>(data.data()),
                                static_cast<std::streamsize>(data.size()*sizeof(*data.data())))),
                "The CAD preview is incomplete.");
    };
    std::array<std::uint64_t,4> header{};
    read(header);
    require(header[0]==Preview::format && header[1]>0 && header[2]>0 &&
            std::max({header[1],header[2],header[3]})<=Preview::limit,
            "Invalid CAD preview header.");
    Preview p;
    p.points.resize(header[1]);
    p.triangles.resize(header[2]);
    p.edges.resize(header[3]);
    p.parts.resize(header[2]);
    read(p.points);
    read(p.triangles);
    read(p.edges);
    read(p.parts);
    require(input.peek()==std::char_traits<char>::eof(),"Unexpected trailing CAD preview data.");
    for (const auto& point:p.points)
        for (double x:point)
            if (!std::isfinite(x) || std::abs(x)>1e12) throw std::runtime_error("Invalid CAD preview coordinate.");
    for (int part:p.parts) if (part<=0) throw std::runtime_error("Invalid CAD preview part.");
    const auto connectivity=[&](const auto& rows) {
        for (const auto& row:rows)
            for(auto i:row) if (i>=p.points.size()) throw std::runtime_error("Invalid CAD preview index.");
    };
    connectivity(p.triangles);
    connectivity(p.edges);
    poll();
    return p;
}

Shape import_shape(const fs::path& path,const Check& check) {
    const auto ext=extension(path);
    require(fs::is_regular_file(path),"Expected a regular CAD file.");
    Job job;
    const auto source=load(path,32*1024*1024);
    if(ext==".brep") return normalize(job,source,check);
    if(ext==".step")
        require(source.substr(0,256).find("ISO-10303-21")!=std::string::npos,"Invalid STEP header.");
    else require(source.size()>72 && source[72]=='S',"Invalid IGES start section.");
    save(job.dir/("input"+ext),source);
    exchange(job,"input"+ext,"input.brep",check);
    return invoke(job,{{"op","read"}},check);
}

void export_shape(const std::string& brep,const fs::path& path,const Check& check) {
    const auto ext=extension(path);
    require(!fs::exists(path) && !fs::is_symlink(path),"CAD export requires a new filename.");
    Job job;
    auto data=normalize(job,brep,check).brep;
    if(ext!=".brep") {
        exchange(job,"model.brep","output"+ext,check);
        data=load(job.dir/("output"+ext),32*1024*1024);
    }
    publish_file(path,[&](std::ostream& stream){stream<<data;},check);
}

Mesh generate(const std::string& brep,const Settings& opts,const Check& check) {
    Job job;
    const auto shape=normalize(job,brep,check);
    const auto& mode=opts.mode;
    const bool xy=shape.dim==2 && std::max(std::abs(shape.bounds[2]),std::abs(shape.bounds[5]))<=1e-12;
    int dim=0;
    if(mode=="auto") dim=shape.dim==3?3:(xy?2:4);
    else if(mode=="preview") dim=xy?2:4;
    else if(mode=="surface") dim=4;
    else if(mode=="volume" && shape.dim==3) dim=3;
    else if(mode=="planar" && xy) dim=2;
    else throw std::runtime_error("Choose auto, planar (XY at z=0), surface, or volume (closed solids).");
    save(job.dir/"model.geo",meshProgram(shape,dim,opts));
    job.run(true,check);
    auto mesh=read_mesh(job.dir/"mesh.msh",dim,check);
    require(std::max({mesh.cells.rows,mesh.vertices.rows,mesh.boundary.rows,mesh.interfaces.rows,mesh.midpoints.rows})<=100000,
            "CAD mesh exceeds the Studio matrix limit of 100000 rows. Increase the target element size.");
    remap(mesh.boundary,opts.boundaryMap,"boundary_map");
    remap(mesh.regions,opts.regionMap,"region_map");
    if(dim==2) for(std::size_t i=2;i<mesh.boundary.values.size();i+=3)
        require(mesh.boundary.values[i]<=1000000,"Planar boundary IDs must be in 1..1000000 for trimesh.");
    require((opts.geometryOrder==2)==(mesh.midpoints.rows>0),"Mesher returned the wrong geometry order.");
    validate(mesh);
    if (mesh.midpoints.rows) mesh.measure=curvedMeasure(mesh,check);
    return mesh;
}
} // namespace penta::cad
