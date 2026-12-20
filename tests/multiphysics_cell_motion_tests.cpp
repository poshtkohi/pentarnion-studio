#include "penta/cell_motion.hpp"
#include <iostream>

using namespace penta::mp::cell;

namespace {
void check(bool ok,const char* message) {
    if(!ok) throw std::runtime_error(message);
}
void near(double actual,double expected,double tol,const char* message) {
    check(std::abs(actual-expected)<tol,message);
}
Input example() {
    Input in;
    in.mode="swelling";
    in.mesh.dimension=3;
    in.mesh.points={{1,1,1},{1,6,1},{1,1,6},{6,1,1},{-4,1,1}};
    in.mesh.cells={{0,1,2,3},{0,2,1,4}};
    return in;
}

void coupledTest() {
    auto in=example();
    const auto out=motion(in);
    const auto& m=out.metrics;
    check(m.at("volume_ratio")>1 && m.at("final_pressure")>0,"Hypotonic bath");
    check(m.at("gate_max")>m.at("gate_min") && m.at("gate_min")>0 && m.at("gate_max")<1,
          "Heterogeneous gating");
    check(m.at("mass_error")<1e-12 && m.at("charge_error")<1e-21,"Coupled charge and mass balance");
    check(m.at("voltage_mean")>-.065,"Active transport");
    near(m.at("final_pressure"),15000*(1+m.at("cytoplasm_mean")/10)*(m.at("volume_ratio")-1),
         1e-10,"Pressure uses final concentration and strain");
    const auto& field=out.fields.at(3);
    check(field.displacement && field.name=="displacement" && field.vectors.size()==11,
          "Displacement metadata");
    const double strain=m.at("radius_ratio")-1;
    near(m.at("volume_ratio"),std::pow(1+strain,3),1e-13,"Volume scale");
    near(field.vectors.back()[3][0],5*strain,1e-12,"Motion in mesh units");
    near(field.vectors.back()[4][0],-5*strain,1e-12,"Motion about centroid");
    near(field.vectors.back()[1][1],3.75*strain,1e-12,"Volume centroid");
    const auto& vec=field.vectors.back()[3];
    near(field.values.back()[3],std::hypot(vec[0],vec[1],vec[2]),1e-12,"Displacement magnitude");
    const auto& t=out.traces;
    for(std::size_t k=0;k<t.at("relative_volume").size();++k) {
        double v=t.at("relative_volume")[k];
        near(v*t.at("cytoplasm")[k]+(6-v)*t.at("bath")[k],110,1e-11,"Salt inventory");
    }
    in.parameters["osmolyte_out"]=320;
    const auto shrink=motion(in);
    check(shrink.metrics.at("volume_ratio")<1 && shrink.metrics.at("final_pressure")<0,
          "Hypertonic bath");
}

void equilibriumTest() {
    auto in=example();
    in.parameters={{"gradient",0},{"bath_initial",10},{"osmolyte_out",300},{"voltage_initial",0}};
    const auto out=motion(in);
    near(out.metrics.at("volume_ratio"),1,1e-13,"Isotonic equilibrium");
    near(out.metrics.at("voltage_mean"),0,1e-13,"Voltage at equilibrium");
    near(out.metrics.at("peak_strain"),0,1e-13,"Stationary cell");
    in.parameters={{"hydraulic",0}};
    near(motion(in).metrics.at("volume_ratio"),1,1e-13,"Water-tight membrane");
}

void capacitorTest() {
    auto in=example();
    in.parameters={{"gradient",0},{"conductance",0}};
    const auto out=motion(in);
    const auto& m=out.metrics;
    near(m.at("voltage_mean")*std::pow(m.at("radius_ratio"),2),-.065,1e-11,"Conserved charge on stretching membrane");
    near(m.at("cytoplasm_mean")*m.at("volume_ratio"),10,1e-11,"Conserved internal solute");
    near(m.at("bath_mean")*(6-m.at("volume_ratio")),100,1e-11,"Conserved external solute");
    in.parameters["stretch_gain"]=0;
    check(motion(in).metrics.at("gate_mean")<m.at("gate_mean"),"Mechanosensitive gate");
    in.parameters["stiffness_gain"]=0;
    check(motion(in).metrics.at("volume_ratio")<m.at("volume_ratio"),"Concentration softening");
    in.parameters["viscosity"]=1e6;
    check(motion(in).metrics.at("volume_ratio")<m.at("volume_ratio")-.001,"Fluid drag");
}

void stepTest() {
    auto in=example();
    in.parameters={{"steps",1},{"frames",2},{"gradient",0},{"duration",.001}};
    double observed=0;
    const auto out=motionWithKinetics(in,[&](auto){
        ChannelKinetics k;
        k.advance=[&](ChannelContext c,double,std::span<double>){observed=c.strain;};
        k.evaluate=[](ChannelContext c,std::span<const double>){
            return ChannelResponse{0,0,0,.5+10*c.strain};
        };
        return k;
    });
    const double ratio=out.metrics.at("volume_ratio");
    near(observed,std::cbrt(ratio)-1,1e-13,"Kinetics on displaced surface");
    near(out.metrics.at("gate_mean"),.5+10*observed,1e-13,"Strain-dependent open probability");
    // Two congruent right tetrahedra. Verify that speed times initial area
    // and step size agrees with the total change in enclosed volume.
    const double area=(2+std::sqrt(3.))*25e-12,volume=125e-18/3.;
    near(.001*area*out.traces.at("water_speed").back()/volume,ratio-1,1e-13,"Water balance");
    in.parameters["viscosity"]=-1;
    try {motion(in);}
    catch(const std::invalid_argument&){return;}
    throw std::runtime_error("Negative viscosity accepted.");
}
} // namespace

int main() {
    try {
        coupledTest();
        equilibriumTest();
        capacitorTest();
        stepTest();
        std::cout<<"Cell motion tests passed.\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr<<e.what()<<'\n';
        return 1;
    }
}
