#include "penta/model_file.hpp"

#include <cstdint>
#include <iostream>
#include <limits>
#include <stdexcept>

using namespace penta::mp;
using namespace penta::mp::builder;

namespace {
void expect(bool ok,const char* what) {
    if (!ok) throw std::runtime_error(what);
}

template<class F> void reject(F test) {
    try { test(); }
    catch (const std::invalid_argument&) {return;}
    throw std::runtime_error("Bad PMP data accepted.");
}

// Recompute the trailer independently. Corruption tests also need to
// exercise the length, mesh and field checks behind the checksum.
std::string seal(std::string body) {
    std::uint32_t crc=0xffffffffU;
    for (unsigned char c:body) {
        crc^=c;
        for (int i=0;i<8;++i) crc=(crc>>1)^((crc&1)?0xedb88320U:0U);
    }
    crc^=0xffffffffU;
    for (int i=0;i<4;++i) body.push_back(char((crc>>(8*i))&255));
    return body;
}

ModelFile sample() {
    ModelFile file;
    file.gamma=0.5;
    file.model=parse(R"(
% A solver is not needed to reopen cached fields.
record plate=cadrectangle(0,0,1,1);
record grid=cadmesh(plate,0.25);
assert(0==1);
)");
    file.mesh=scene::Mesh{2,{{0,0,0},{1,0,0},{1,1,0},{0,1,0}},
        {{0,1,2},{0,2,3}},{{0,1},{1,2}},{3,5},{17,18}};
    file.resultMesh=scene::Mesh{3,{{0,0,0},{1,0,0},{0,1,0},{0,0,1}},
        {{0,1,2,3}},{{0,1,2}},{7},{12}};
    scene::Field temperature;
    temperature.name="T";
    temperature.unit="\xc2\xb0" "C";
    temperature.times={0,0.125};
    temperature.values={{1,2,3,4},{0.5,1,2,3}};
    scene::Field displacement;
    displacement.name="u";
    displacement.unit="m";
    displacement.times={1};
    displacement.values={{0,0,0.5,0}};
    displacement.vectors={{{0,0,0},{0,0,0},{0,0,-0.5},{0,0,0}}};
    displacement.displacement=true;
    file.fields={temperature,displacement};
    return file;
}

void roundTrips() {
    const auto empty=encode(ModelFile{});
    expect(empty.substr(0,12)==std::string("PENTAPMP\1\0\0\0",12),"magic or version");
    expect(empty==seal(empty.substr(0,empty.size()-4)),"CRC-32");
    expect(decode(empty).model.steps.empty(),"empty model");

    auto f=sample();
    const auto bytes=encode(f);
    auto d=decode(bytes);
    expect(d.model==f.model && d.gamma==0.5 && encode(d)==bytes,"source and context");
    expect(d.mesh && d.mesh->cells==f.mesh->cells && d.mesh->tags==f.mesh->tags &&
           d.mesh->regions==f.mesh->regions && d.mesh->faces==f.mesh->faces,"mesh snapshot");
    expect(d.resultMesh && d.resultMesh->dimension==3 && d.resultMesh->points==f.resultMesh->points &&
           d.fields.size()==2 && d.fields[0].times==f.fields[0].times &&
           d.fields[0].values==f.fields[0].values && d.fields[0].unit==f.fields[0].unit &&
           d.fields[1].vectors==f.fields[1].vectors && d.fields[1].displacement,"field snapshots");
    const scene::Geometry view(*d.resultMesh);
    for (const auto& field:d.fields) {
        view.validate(field);
        for (std::size_t i=0;i<field.times.size();++i) {
            scene::View frame;
            frame.frame=i;
            frame.deformation=field.displacement?1:0;
            expect(view.surface(&field,frame).size()==4,"result surface");
        }
    }
    f.mesh.reset();
    expect(decode(encode(f)).fields.size()==2,"results alone");
    f=sample();
    f.resultMesh.reset();
    f.fields.clear();
    expect(decode(encode(f)).mesh->dimension==2,"mesh alone");
    f.mesh.reset();
    f.languageVersion="0.1";
    auto compact=decode(encode(f));
    expect(!compact.mesh && !compact.resultMesh && compact.fields.empty() &&
           compact.languageVersion=="0.1" && compact.model==f.model,"compact model");
}

void invalidFile() {
    const auto bytes=encode(sample());
    for (std::size_t i=0;i<bytes.size();++i)
        reject([&]{decode(std::string_view(bytes).substr(0,i));});
    auto damaged=bytes;
    damaged[damaged.find("plate")]='x';
    reject([&]{decode(damaged);});

    const auto body=bytes.substr(0,bytes.size()-4);
    auto bad=[&](std::size_t offset,std::size_t n,std::string replacement) {
        auto broken=body;
        broken.replace(offset,n,replacement);
        reject([&]{decode(seal(broken));});
    };
    bad(0,1,"?");
    bad(8,1,"\2");
    bad(12,1,"\4");
    bad(16,4,std::string(4,char(255)));
    bad(body.find("A_gamma"),1,"B");
    bad(body.find("0.2"),3,"9.9");
    bad(body.find("solver"),2,"\xc0\x80");
    bad(body.find("assert"),6,"delete");
    bad(body.size(),0,"extra");
    bad(body.size()-1,1,"");

    ModelFile header=sample();
    header.mesh.reset();
    header.resultMesh.reset();
    header.fields.clear();
    const auto mesh=encode(header).size()-4;
    bad(mesh,1,"\5");
    bad(mesh+4,4,std::string(4,char(255)));
    bad(mesh+8+4*24+4,1,"\7"); // first cell references an absent vertex
    bad(body.size()-8,8,std::string(8,char(255))); // NaN in the last vector
}

void invalidInput() {
    auto invalid=[](auto change) {
        auto f=sample();
        change(f);
        reject([&]{encode(f);});
    };
    invalid([](auto& f){f.algebraId="unknown";});
    invalid([](auto& f){f.gamma=-1;});
    invalid([](auto& f){f.gamma=std::numeric_limits<double>::quiet_NaN();});
    invalid([](auto& f){f.fields.clear();});
    invalid([](auto& f){f.resultMesh.reset();});
    invalid([](auto& f){f.mesh->tags.pop_back();});
    invalid([](auto& f){f.mesh->regions[0]=-1;});
    invalid([](auto& f){f.resultMesh->points[0]=f.resultMesh->points[1];});
    invalid([](auto& f){f.fields[0].times[1]=0;});
    invalid([](auto& f){f.fields[0].values[0].pop_back();});
    invalid([](auto& f){f.fields[0].values[1][1]=std::numeric_limits<double>::infinity();});
    invalid([](auto& f){f.fields[1].vectors.clear();});
    invalid([](auto& f){f.fields[1].unit=std::string(4097,'x');});
    invalid([](auto& f){f.fields.resize(257);});
}
} // namespace

int main() {
    try {
        roundTrips();
        invalidFile();
        invalidInput();
        std::cout<<"Model document checks passed.\n";
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
