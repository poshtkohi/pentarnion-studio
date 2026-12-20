#pragma once
#include <penta/fsi.hpp>
#include <penta/moving_transport.hpp>
#include <penta/motion_view.hpp>

namespace penta::runtime::motion {
struct Table {
    std::vector<double> values;
    std::size_t cols=1;
    std::size_t rows() const { return values.size()/cols; }
};
struct Data {
    std::map<std::string,std::string> text;
    std::map<std::string,double> scalar;
    std::map<std::string,std::size_t> count;
    std::map<std::string,Table> tables;
};
struct Request {
    std::string command,benchmark;
    mp::Component primary,structure;
    mp::FlowStudy flow;
    mp::SolidStudy solid;
    std::vector<mp::Point> initialVelocity;
    mp::FlowVectorLaw profile, displacement, velocity;
    std::map<std::string,std::string> text;
    std::map<std::string,Table> data;
    std::optional<Data> restart;
    std::string option(const std::string&,std::string fallback={}) const;
    double number(const std::string&,double fallback=0) const;
    int integer(const std::string&,int fallback,int maximum,int minimum=1) const;
    std::vector<double> list(const std::string&,std::size_t limit=120) const;
};
struct Result {
    Data summary;
    std::vector<Data> frames;
};
Result run(Request request,const mp::Check& check);
mp::Space restoreSpace(const Data&,const std::string& prefix,const mp::Check& check);
std::vector<mp::Point> points(const Table&);
struct View {
    std::string quantity,vectors;
    std::size_t coordinate=0;
    mp::ViewOptions options;
    bool overlay=true;
};
mp::FieldView render(const Data&,View,std::string& unit,const mp::Check&);
Table probe(const Data&,const Table&,const View&,const mp::Check&);
} // namespace penta::runtime::motion
