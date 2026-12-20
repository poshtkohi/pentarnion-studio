#pragma once

#include "mp.hpp"

namespace penta::mp {

// Store the model, mesh, solver settings and any host metadata in payload.
// It is an opaque byte string. The host owns validation of its schema.
// Native hosts can also store arrays directly, in their declared order.
// This is a state restart. Reinitialise multistep integration on resume.
struct Checkpoint {
    std::string compatibility; // required host schema or model identifier
    std::string payload;
    double time=0;
    std::vector<std::vector<double>> state;
    std::vector<double> parameters;
    std::vector<std::uint64_t> eventCounts;
};

// Canonical little-endian binary64 and unsigned integers. The version and
// CRC-32 protect against unsupported formats and accidental corruption.
// The CRC is not authentication. Never execute bytes from a checkpoint.
// No filesystem or solver dependencies. maxBytes bounds the encoded size.
std::string encodeCheckpoint(const Checkpoint& data,
                             std::size_t maxBytes=512U*1024*1024,const Check& check={});
Checkpoint decodeCheckpoint(std::string_view bytes,std::string_view expectedCompatibility,
                            std::size_t maxBytes=512U*1024*1024,const Check& check={});
} // namespace penta::mp
