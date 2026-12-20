#include "penta/model_file.hpp"

#include <algorithm>
#include <bit>
#include <climits>
#include <cmath>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace penta::mp::builder {
namespace {
using U32=std::uint32_t;
using U64=std::uint64_t;
static_assert(CHAR_BIT==8 && sizeof(double)==8 && std::numeric_limits<double>::is_iec559);

// PMP v1. Integers and lengths are little-endian u32, floating-point
// values are little-endian IEEE binary64. Strings have byte lengths.
// The final CRC-32 detects accidental damage to any preceding byte.
constexpr std::string_view magic="PENTAPMP";
constexpr U32 version=1, meshBit=1, resultBit=2;
constexpr std::size_t maxItems=1000000, maxFields=256, maxFrames=10000;
constexpr std::size_t maxSource=1024*1024, maxLabel=4096;

void require(bool ok,const char* message) {
    if (!ok) throw std::invalid_argument(message);
}

U32 checksum(std::string_view data) {
    static constexpr auto table=[]{
        std::array<U32,256> entries{};
        for (U32 i=0;i<entries.size();++i) {
            U32 v=i;
            for (int k=0;k<8;++k) v=(v>>1)^((v&1)?0xedb88320u:0u);
            entries[i]=v;
        }
        return entries;
    }();
    U32 crc=0xffffffffu;
    for (unsigned char ch:data) crc=table[(crc^ch)&255]^(crc>>8);
    return crc^0xffffffffu;
}

bool utf8(std::string_view bytes) {
    std::size_t i=0;
    while (i<bytes.size()) {
        const unsigned char c=bytes[i++];
        if (!c) return false;
        if (c<0x80) continue;
        if (c<0xc2 || c>0xf4) return false;
        const int n=c<0xe0?1:c<0xf0?2:3;
        U32 code=c&(0x3f>>n);
        for (int j=0;j<n;++j) {
            if (i==bytes.size()) return false;
            const unsigned char v=bytes[i++];
            if ((v&0xc0)!=0x80) return false;
            code=(code<<6)|(v&0x3f);
        }
        if ((n==2 && code<0x800) || (n==3 && code<0x10000) ||
            (code>=0xd800 && code<=0xdfff) || code>0x10ffff) return false;
    }
    return true;
}

struct Writer {
    std::string data;
    void room(std::size_t count,std::size_t width=1) const {
        require(count<=(maxFileBytes-data.size())/width,
                "Model exceeds 256 MiB. Save without mesh and results.");
    }
    template<class Integer> void put(Integer value) {
        room(sizeof(value));
        for (std::size_t i=0;i<sizeof(value);++i) {
            data.push_back(std::bit_cast<char>(static_cast<unsigned char>(value)));
            value>>=8;
        }
    }
    void word(std::size_t n) {
        require(n<=std::numeric_limits<U32>::max(),"Invalid model integer.");
        put(static_cast<U32>(n));
    }
    void real(double v) {
        require(std::isfinite(v),"Cannot save a nonfinite model value.");
        put(std::bit_cast<U64>(v));
    }
    void text(std::string_view s,std::size_t limit) {
        require(s.size()<=limit && utf8(s),"Invalid or oversized UTF-8 text in model.");
        word(s.size());
        room(s.size());
        data.append(s);
    }
    template<class T> void list(const std::vector<T>& values,std::size_t limit,std::size_t width) {
        require(values.size()<=limit,"Model snapshot exceeds the array limit.");
        word(values.size());
        room(values.size(),width);
    }
    template<class T> void fixed(const std::vector<T>& values,std::size_t count) {
        require(values.size()==count,"Inconsistent model frame size.");
    }
};

struct Reader {
    std::string_view data;
    std::string_view read(std::size_t size) {
        require(size<=data.size(),"Truncated model file.");
        auto block=data.substr(0,size);
        data.remove_prefix(size);
        return block;
    }
    template<class Integer> Integer get() {
        auto bytes=read(sizeof(Integer));
        Integer x=0;
        for (std::size_t i=0;i<bytes.size();++i)
            x|=Integer(static_cast<unsigned char>(bytes[i]))<<(8*i);
        return x;
    }
    template<class Integer> void word(Integer& n) {
        const U32 value=get<U32>();
        require(value<=std::numeric_limits<Integer>::max(),"Invalid model integer.");
        n=static_cast<Integer>(value);
    }
    void real(double& v) {
        v=std::bit_cast<double>(get<U64>());
        require(std::isfinite(v),"Nonfinite value in model file.");
    }
    void text(std::string& s,std::size_t limit) {
        const U32 size=get<U32>();
        require(size<=limit,"Oversized text in model file.");
        auto block=read(size);
        require(utf8(block),"Invalid UTF-8 in model file.");
        s=block;
    }
    template<class T> void list(std::vector<T>& values,std::size_t limit,std::size_t width) {
        const U32 size=get<U32>();
        require(size<=limit && size<=data.size()/width,"Invalid or truncated model array.");
        values.resize(size);
    }
    // Counts here are implied by the bounded point and frame arrays.
    template<class T> void fixed(std::vector<T>& values,std::size_t count) {
        values.resize(count);
    }
};

// Share the exact layout between the reader and writer. Each variable
// count must fit in the remaining bytes before the reader allocates it.
template<class IO,class Mesh> void meshData(IO& io,Mesh& mesh) {
    io.word(mesh.dimension);
    require(mesh.dimension==2 || mesh.dimension==3,"Invalid mesh dimension.");
    io.list(mesh.points,maxItems,24);
    for (auto& p:mesh.points) for (auto& x:p) io.real(x);
    io.list(mesh.cells,maxItems,16);
    for (auto& c:mesh.cells) for (auto& i:c) io.word(i);
    io.list(mesh.faces,maxItems,12);
    for (auto& face:mesh.faces) for (auto& i:face) io.word(i);
    io.list(mesh.regions,mesh.cells.size(),4);
    for (auto& r:mesh.regions) {
        io.word(r);
        require(r>0,"Invalid region identifier.");
    }
    io.list(mesh.tags,mesh.faces.size(),4);
    for (auto& t:mesh.tags) {
        io.word(t);
        require(t>=0,"Invalid face tag.");
    }
}

template<class IO,class Fields> void fieldData(IO& io,Fields& fields,std::size_t vertices) {
    io.list(fields,maxFields,16);
    require(!fields.empty() && vertices>0,"Missing result data.");
    std::size_t remainingFrames=100000;
    for (auto& field:fields) {
        io.text(field.name,maxLabel);
        io.text(field.unit,maxLabel);
        U32 flags=(!field.vectors.empty()?1u:0u)|(field.displacement?2u:0u);
        io.word(flags);
        require(flags==0 || flags==1 || flags==3,"Invalid field type.");
        if constexpr (!std::is_const_v<Fields>) field.displacement=(flags&2)!=0;
        io.list(field.times,std::min(maxFrames,remainingFrames),8+vertices*(flags?32:8));
        remainingFrames-=field.times.size();
        for (auto& t:field.times) io.real(t);
        io.fixed(field.values,field.times.size());
        for (auto& frame:field.values) {
            io.fixed(frame,vertices);
            for (auto& v:frame) io.real(v);
        }
        if (flags) {
            io.fixed(field.vectors,field.times.size());
            for (auto& frame:field.vectors) {
                io.fixed(frame,vertices);
                for (auto& p:frame) for (auto& x:p) io.real(x);
            }
        }
    }
}

void checkSurface(const scene::Geometry& geometry) {
    require(geometry.mesh().dimension==2 || !geometry.mesh().faces.empty(),
            "The volume mesh has no displayable faces.");
}

template<class IO,class File> void payload(IO& io,File& file,std::string& script) {
    io.text(file.algebraId,64);
    io.text(file.languageVersion,16);
    io.real(file.gamma);
    require(file.algebraId=="A_gamma_v1" && file.gamma>=0 && file.gamma<=1,
            "Unsupported model algebra or gamma.");
    require(file.languageVersion=="0.2" || file.languageVersion=="0.1",
            "Unsupported model language version.");
    io.text(script,maxSource);
    if constexpr (!std::is_const_v<File>) file.model=parse(script);
    if (file.mesh) {
        meshData(io,*file.mesh);
        checkSurface(scene::Geometry(*file.mesh));
    }
    if (file.resultMesh) {
        meshData(io,*file.resultMesh);
        const scene::Geometry checked(*file.resultMesh);
        checkSurface(checked);
        fieldData(io,file.fields,file.resultMesh->points.size());
        for (const auto& field:file.fields) checked.validate(field);
    }
}
} // namespace

std::string encode(const ModelFile& file) {
    require(file.resultMesh.has_value()==!file.fields.empty(),"Save results together with their mesh.");
    Writer out{std::string(magic)};
    out.word(version);
    out.word((file.mesh?meshBit:0u)|(file.resultMesh?resultBit:0u));
    auto script=source(file.model);
    payload(out,file,script);
    out.word(checksum(out.data));
    return std::move(out.data);
}

ModelFile decode(std::string_view bytes) {
    require(bytes.size()<=maxFileBytes,"Model file exceeds 256 MiB.");
    require(bytes.size()>=magic.size()+12 && bytes.starts_with(magic),"Invalid PMP model header.");
    const auto body=bytes.substr(0,bytes.size()-4);
    Reader in{body.substr(magic.size())};
    require(in.get<U32>()==version,"Unsupported PMP model version.");
    require(checksum(body)==Reader{bytes.substr(body.size())}.get<U32>(),"PMP model checksum mismatch.");
    const auto flags=in.get<U32>();
    require(!(flags&~(meshBit|resultBit)),"Unsupported PMP model sections.");
    ModelFile file;
    if (flags&meshBit) file.mesh.emplace();
    if (flags&resultBit) file.resultMesh.emplace();
    std::string script;
    payload(in,file,script);
    require(in.data.empty(),"Unexpected trailing data in model file.");
    return file;
}
} // namespace penta::mp::builder
