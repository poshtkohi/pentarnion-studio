#pragma once
#include "cad_backend.hpp"
namespace penta::cad::detail {
struct Job {
    std::filesystem::path dir;
    Job();
    Job(const Job&)=delete;
    Job& operator=(const Job&)=delete;
    ~Job();
    void run(bool mesher,const Check& check) const;
};
}
