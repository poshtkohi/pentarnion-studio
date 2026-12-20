#include "penta/checkpoint.hpp"

#include <bit>
#include <climits>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace penta::mp {
namespace {
using Id=std::size_t;
using U32=std::uint32_t;
using U64=std::uint64_t;
static_assert(CHAR_BIT==8 && sizeof(double)==8 && std::numeric_limits<double>::is_iec559);
static_assert(sizeof(Id)<=sizeof(U64));

// v1. Magic, version, compatibility length, time, state/parameter/event
// counts, payload length, compatibility, length-prefixed field blocks,
// parameters, event counters, payload, CRC over all preceding bytes.
// Lengths of payload and field blocks are u64. Other counts are u32.
constexpr std::string_view magic="PMPSTATE";
constexpr U32 version=1;
constexpr Id fixedSize=8+4+4+8+4+4+4+8+4;
constexpr Id chunk=16384;

constexpr auto crcTable=[]{
    std::array<U32,256> table{};
    for (U32 i=0;i<table.size();++i) {
        U32 x=i;
        for (int j=0;j<8;++j) x=(x>>1)^((x&1)?0xedb88320U:0U);
        table[i]=x;
    }
    return table;
}();

U32 crc(std::string_view bytes,const Check& check) {
    U32 x=0xffffffffU;
    while (!bytes.empty()) {
        if (check) check();
        const auto part=bytes.substr(0,chunk);
        for (unsigned char ch:part) x=crcTable[(x^ch)&255]^(x>>8);
        bytes.remove_prefix(part.size());
    }
    return x^0xffffffffU;
}

void copyBytes(std::string& dst,std::string_view bytes,const Check& check) {
    while (!bytes.empty()) {
        if (check) check();
        const auto part=bytes.substr(0,chunk);
        dst.append(part);
        bytes.remove_prefix(part.size());
    }
}

double finite(double x) {
    if (!std::isfinite(x)) throw std::invalid_argument("Nonfinite checkpoint time, parameter or state.");
    return x;
}

void validate(U64 identity,U64 fields,U64 parameters,U64 events,U64 payload) {
    if (!identity || identity>256) throw std::invalid_argument("Checkpoint identity must have 1 to 256 bytes.");
    if (fields>16 || parameters>96 || events>100000)
        throw std::invalid_argument("Checkpoint exceeds the field, parameter or event limit.");
    if (!payload && !fields) throw std::invalid_argument("Checkpoint has no model payload or native state.");
}

Id encodedSize(const Checkpoint& c,Id maxBytes) {
    validate(c.compatibility.size(),c.state.size(),c.parameters.size(),c.eventCounts.size(),c.payload.size());
    Id size=0;
    const auto add=[&](Id n,Id width=1) {
        if (n>(maxBytes-size)/width) throw std::length_error("Checkpoint exceeds the byte limit.");
        size+=n*width;
    };
    add(fixedSize);
    add(c.compatibility.size());
    for (const auto& field:c.state) {
        if (field.empty()) throw std::invalid_argument("Empty checkpoint state block.");
        add(8);
        add(field.size(),8);
    }
    add(c.parameters.size(),8);
    add(c.eventCounts.size(),8);
    add(c.payload.size());
    return size;
}

template<class T> void put(std::string& out,T x) {
    for (Id i=0;i<sizeof(T);++i) {
        out.push_back(std::bit_cast<char>(static_cast<unsigned char>(x)));
        x>>=8;
    }
}

struct Reader {
    std::string_view bytes;
    std::string_view read(U64 n) {
        if (n>bytes.size()) throw std::invalid_argument("Truncated checkpoint block.");
        const auto part=bytes.substr(0,static_cast<Id>(n));
        bytes.remove_prefix(part.size());
        return part;
    }
    template<class T> T get() {
        const auto part=read(sizeof(T));
        T x=0;
        for (Id i=0;i<sizeof(T);++i) x|=T(static_cast<unsigned char>(part[i]))<<(8*i);
        return x;
    }
    double real() { return finite(std::bit_cast<double>(get<U64>())); }
    void array(std::vector<double>& data,U64 count,const Check& check) {
        if (count>bytes.size()/8) throw std::invalid_argument("Truncated checkpoint data.");
        data.reserve(static_cast<Id>(count));
        for (Id i=0;i<count;++i) {
            if (check && i%2048==0) check();
            data.push_back(real());
        }
    }
};
} // namespace

std::string encodeCheckpoint(const Checkpoint& c,Id maxBytes,const Check& check) {
    if (check) check();
    std::string out;
    out.reserve(encodedSize(c,maxBytes));
    out.append(magic);
    put(out,version);
    put(out,static_cast<U32>(c.compatibility.size()));
    put(out,std::bit_cast<U64>(finite(c.time)));
    put(out,static_cast<U32>(c.state.size()));
    put(out,static_cast<U32>(c.parameters.size()));
    put(out,static_cast<U32>(c.eventCounts.size()));
    put(out,static_cast<U64>(c.payload.size()));
    out.append(c.compatibility);
    for (const auto& field:c.state) {
        put(out,static_cast<U64>(field.size()));
        for (Id i=0;i<field.size();++i) {
            if (check && i%2048==0) check();
            put(out,std::bit_cast<U64>(finite(field[i])));
        }
    }
    for (double p:c.parameters) put(out,std::bit_cast<U64>(finite(p)));
    for (Id i=0;i<c.eventCounts.size();++i) {
        if (check && i%2048==0) check();
        put(out,c.eventCounts[i]);
    }
    copyBytes(out,c.payload,check);
    put(out,crc(out,check));
    return out;
}

Checkpoint decodeCheckpoint(std::string_view bytes,std::string_view expected,Id maxBytes,const Check& check) {
    if (check) check();
    if (bytes.size()>maxBytes) throw std::length_error("Checkpoint exceeds the byte limit.");
    if (bytes.size()<fixedSize || !bytes.starts_with(magic))
        throw std::invalid_argument("Invalid checkpoint header.");
    const auto body=bytes.substr(0,bytes.size()-4);
    Reader in{body};
    in.read(magic.size());
    if (in.get<U32>()!=version) throw std::invalid_argument("Unsupported checkpoint version.");
    if (crc(body,check)!=Reader{bytes.substr(body.size())}.get<U32>())
        throw std::invalid_argument("Checkpoint checksum mismatch.");

    Checkpoint c;
    const auto identity=in.get<U32>();
    c.time=in.real();
    const auto fields=in.get<U32>(),parameters=in.get<U32>(),events=in.get<U32>();
    const auto payload=in.get<U64>();
    validate(identity,fields,parameters,events,payload);
    if (in.read(identity)!=expected) throw std::invalid_argument("Incompatible checkpoint identity.");
    c.compatibility=expected;
    // Bound the variable sections independently before allocating arrays.
    if (payload>in.bytes.size() || in.bytes.size()-payload<U64(parameters+events)*8)
        throw std::invalid_argument("Invalid checkpoint payload size.");
    const auto arrayBytes=in.bytes.size()-static_cast<Id>(payload)-Id(parameters+events)*8;
    Reader arrays{in.read(arrayBytes)};
    c.state.resize(fields);
    for (auto& field:c.state) {
        const U64 n=arrays.get<U64>();
        if (!n) throw std::invalid_argument("Empty checkpoint state block.");
        arrays.array(field,n,check);
    }
    if (!arrays.bytes.empty()) throw std::invalid_argument("Unexpected trailing checkpoint data.");
    in.array(c.parameters,parameters,check);
    c.eventCounts.reserve(events);
    for (Id i=0;i<events;++i) {
        if (check && i%2048==0) check();
        c.eventCounts.push_back(in.get<U64>());
    }
    c.payload.reserve(static_cast<Id>(payload));
    copyBytes(c.payload,in.read(payload),check);
    return c;
}
} // namespace penta::mp
