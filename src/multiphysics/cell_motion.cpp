#include "penta/cell_motion.hpp"

namespace penta::mp::cell {

Output motionWithKinetics(const Input& in,const PatchKinetics& factory) {
    if(in.mode!="swelling") throw std::invalid_argument("Expected the swelling study.");
    in.keys({"length_scale","diffusion","initial","gradient","steps","frames","duration",
             "bath_initial","bath_ratio","capacitance","conductance","voltage_initial",
             "heterogeneity","applied","temperature","counter_diffusion","hydraulic",
             "osmolyte_in","osmolyte_out","modulus","stiffness_gain","viscosity","stretch_gain"});

    const double hydraulic=in.get("hydraulic",2e-11);  // m/(Pa s)
    const double modulus=in.get("modulus",3e4);         // Pa, at reference concentration
    const double gain=in.get("stiffness_gain",1);
    const double viscosity=in.get("viscosity",.001);    // Pa s
    const double inner=in.get("osmolyte_in",300);      // impermeant, mol/m^3
    const double outer=in.get("osmolyte_out",260);
    const double bath=in.get("bath_ratio",5);
    const double initial=in.get("initial",10);
    const double rt=8.31446261815324*in.get("temperature",300);
    if(hydraulic<0 || modulus<0 || gain<0 || viscosity<0 || inner<0 || outer<0)
        throw std::invalid_argument("Hydraulic, mechanical and osmolyte parameters must be nonnegative.");

    // One kinematic mode: isotropic dilation about the volume centroid.
    // The reservoir loses exactly the volume gained by the cell. Pressure
    // uses two mobile species per salt pair plus fixed osmolytes in each
    // compartment. Evaluate stiffness at the current salt concentration.
    auto stiffness=[=](double concentration) {
        return modulus*(1+gain*(concentration/initial))/(1+gain);
    };
    auto water=[=](double ratio,double v0,double a0,double ci,double ce,double dt) {
        const double scale=std::cbrt(ratio);
        const double area=a0*scale*scale;
        const double external=bath+1-ratio; // exterior volume divided by v0
        const double inside=2*ci+inner/ratio;
        const double outside=2*ce+outer*bath/external;
        const double drive=rt*(inside-outside)-stiffness(ci)*(ratio-1);

        // Jw = Lp*(drive - drag*Jw). The radial Stokes resistance is
        // 4*mu/R for a sphere, with R approximated by 3V/A otherwise.
        // Include the linearized pressure response to water redistribution
        // in this step, leaving salt amounts fixed until the ionic solve.
        const double drag=4*viscosity*area/(3*v0*ratio);
        // At fixed internal salt amount, d(ci)/d(ratio) = -ci/ratio.
        // The tangent of stiffness(ci)*(ratio-1) thus equals stiffness(ci/ratio).
        const double restoring=stiffness(ci/ratio)+rt*(inside/ratio+outside/external);
        const double factor=dt*area/v0;
        const double speed=hydraulic*drive/(1+hydraulic*(drag+factor*restoring));
        const double next=ratio+factor*speed;
        if(!(next>0 && next<1+bath) || !std::isfinite(speed))
            throw std::runtime_error("Inadmissible water step. Check bath volume and reduce the time step.");
        return cell_detail::WaterStep{next,speed};
    };
    auto result=cell_detail::evolve(in,factory,water);
    auto& m=result.metrics;
    const double pressure=stiffness(m.at("cytoplasm_mean"))*(m.at("volume_ratio")-1);
    if(!std::isfinite(pressure)) throw std::runtime_error("Nonfinite cell pressure.");
    m["final_pressure"]=pressure;
    return result;
}
Output motion(const Input& in) {return motionWithKinetics(in,{});}

} // namespace penta::mp::cell
