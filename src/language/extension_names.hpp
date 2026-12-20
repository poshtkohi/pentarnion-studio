#pragma once
#include "cad_names.hpp"
#include "multiphysics_names.hpp"
#include <algorithm>
#include <array>
#include <string_view>
namespace penta::language {
inline bool extensionBuiltin(std::string_view name){
    if(cadCommand(name) || multiphysicsCommand(name))return true;
    constexpr std::array names{
        std::string_view("module_info"),std::string_view("module_load"),std::string_view("algebra_check_gamma1"),
        std::string_view("identity_fixture"),std::string_view("identity_verify"),std::string_view("identity_load"),std::string_view("identity_save"),
        std::string_view("ranker_data"),std::string_view("ranker_compare"),std::string_view("lean_info"),std::string_view("lean_export"),std::string_view("lean_check"),
        std::string_view("mltensor"),std::string_view("mlinfo"),std::string_view("mldevices"),
        std::string_view("mlhost"),std::string_view("mlto"),std::string_view("mladd"),std::string_view("mlmul"),
        std::string_view("mlscale"),std::string_view("mlmatmul"),std::string_view("mlreshape"),
        std::string_view("mlsum"),std::string_view("mlmean"),std::string_view("mlsync"),
        std::string_view("mlmodel"),std::string_view("mlinput_like"),std::string_view("mlparameter"),std::string_view("mlconstant"),
        std::string_view("mlbuild"),std::string_view("mlpredict"),std::string_view("mlfit"),std::string_view("mlparams"),
        std::string_view("mlvaluegrad"),std::string_view("mlcontext"),std::string_view("mlstep"),std::string_view("mlsave"),std::string_view("mlload"),
        std::string_view("mltanh"),std::string_view("mlrelu"),std::string_view("mlsub"),std::string_view("mlmse"),
        std::string_view("mlbce_logits"),std::string_view("mlistraining"),
        std::string_view("mlalgmul"),std::string_view("mlcoords"),std::string_view("mlwrap"),
        std::string_view("uicapabilities"), std::string_view("uipanel"), std::string_view("uislider"),
        std::string_view("uicheckbox"), std::string_view("uidropdown"), std::string_view("uibutton"),
        std::string_view("uion"), std::string_view("uishow"), std::string_view("uirun"), std::string_view("uiclose"),
        std::string_view("moviecreate"), std::string_view("moviecapture"), std::string_view("movieinfo"),
        std::string_view("movieplay"), std::string_view("moviepause"), std::string_view("movieseek"),
        std::string_view("figcamera"), std::string_view("movieexport"), std::string_view("movieclose"),
        std::string_view("coordinate_mse"),std::string_view("mltreeplan"),std::string_view("mlpagematmul"),
        std::string_view("spawn"),std::string_view("background"),std::string_view("await"),std::string_view("await_all"),std::string_view("await_any"),std::string_view("task_then"),
        std::string_view("taskinfo"),std::string_view("cancel"),std::string_view("parmap"),std::string_view("parat"),
        std::string_view("parcount"),std::string_view("parvalues"),std::string_view("parvalues_exact"),std::string_view("parscan_exact"),std::string_view("parfilter_exact"),std::string_view("parscan_batch"),std::string_view("parlimits"),std::string_view("parmap_async"),std::string_view("parreceive"),std::string_view("parstreaminfo"),std::string_view("parbatchinfo"),std::string_view("parclose"),std::string_view("parstatus"),std::string_view("parnext"),
        std::string_view("parfold"),std::string_view("parfilter"),std::string_view("parscan"),std::string_view("parcheckpoint"),std::string_view("parhistogram"),
        std::string_view("mutex"),std::string_view("shared"),std::string_view("with_lock"),
        std::string_view("shared_get"),std::string_view("shared_set"),std::string_view("condition"),
        std::string_view("condition_wait"),std::string_view("condition_notify"),std::string_view("channel"),
        std::string_view("send"),std::string_view("receive"),std::string_view("try_send"),std::string_view("try_receive"),
        std::string_view("close_channel"),std::string_view("channel_info"),std::string_view("atomic"),
        std::string_view("atomic_load"),std::string_view("atomic_store"),std::string_view("atomic_exchange"),
        std::string_view("atomic_fetch_add"),std::string_view("atomic_fetch_sub"),std::string_view("atomic_compare_exchange"),
        std::string_view("event"),std::string_view("event_set"),std::string_view("event_reset"),std::string_view("event_wait"),
        std::string_view("semaphore"),std::string_view("with_permit"),std::string_view("team"),std::string_view("team_run"),std::string_view("barrier"),
        std::string_view("bayes_discrete"),std::string_view("bayes_design"),std::string_view("bayes_adaptive_design"),std::string_view("bvpsolve"),
        std::string_view("bayes_linear_gaussian"),std::string_view("bayes_gaussian_design"),std::string_view("bayes_trajectory_design"),std::string_view("bayes_gaussian_schedule"),std::string_view("shapley_gaussian"),std::string_view("shapley_gaussian_quadratic"),
        std::string_view("sdesolve_ito_refine"),std::string_view("sdesolve_ito_system"),std::string_view("mpfdesolve"),std::string_view("mpfderesume"),std::string_view("fdemodel"),std::string_view("caputodiff"),std::string_view("fdesolve"),std::string_view("fderesume"),std::string_view("galerkin_reduce"),std::string_view("pde_discretize"),std::string_view("pde_krylov_reduce"),
        std::string_view("bayes_metropolis"),std::string_view("bayes_hmc"),std::string_view("bayes_hierarchical_hmc"),std::string_view("bayes_slice"),std::string_view("bayes_gaussian_hierarchical"),
        std::string_view("bar"),std::string_view("histplot"),
        std::string_view("femtime"),std::string_view("femtimecoeff"),std::string_view("femtimeslice"),
        std::string_view("formpullback"),
        std::string_view("femmixed"),std::string_view("femmixedplot"),std::string_view("femsolve3_certified"),std::string_view("femsolve3_darcy"),std::string_view("tetrahedralize_volume"),
        std::string_view("daeanalyze"),std::string_view("lineardaesolve"),std::string_view("ddesolve_linear"),std::string_view("ddesolve"),std::string_view("ddesolve_variable"),std::string_view("ddesolve_state"),std::string_view("ddesolve_neutral"),std::string_view("ddesolve_neutral_native"),std::string_view("sde_passage"),
        std::string_view("jacobianpattern"),std::string_view("jacobiansparse"),std::string_view("daestructure"),std::string_view("daeinitialize"),
        std::string_view("tensor_contract"),std::string_view("tensor_reduce"),std::string_view("tensor_weighted_reduce"),std::string_view("tensor_covariance"),std::string_view("tensor_symmetry"),std::string_view("tensor_moment"),std::string_view("tensor_quantile"),std::string_view("tensor"),std::string_view("tensorinfo"),std::string_view("tensorvalues"),std::string_view("tensorcoords"),std::string_view("ndims"),
        std::string_view("filter"),std::string_view("filterstate"),std::string_view("filtfilt"),std::string_view("butter"),std::string_view("spectrogram"),std::string_view("istft"),std::string_view("cpsd"),std::string_view("mscohere"),std::string_view("peakprops"),std::string_view("distpdf"),std::string_view("distcdf"),std::string_view("distinv"),std::string_view("distrand"),std::string_view("meshintersect"),
        std::string_view("savearchive"),std::string_view("loadarchive"),std::string_view("archiveinfo"),std::string_view("archiveartifact"),std::string_view("migrateexperiment"),std::string_view("experimentcatalog"),std::string_view("catalogueentry"),std::string_view("replayexperiment"),
        std::string_view("femsystem"),std::string_view("femsystemplot"),std::string_view("femevaluate"),std::string_view("femadapt"),std::string_view("meshadapt"),
        std::string_view("wordfit"),std::string_view("odemultistartfit"),std::string_view("odeprofilefit"),std::string_view("odefitbootstrap"),
        std::string_view("pdemultistartfit"),std::string_view("pdeprofilefit"),std::string_view("pdefitbootstrap"),
        std::string_view("pdeflux"),std::string_view("pdeimplicit"),std::string_view("pdeimplicitcoeff"),std::string_view("pdeimplicitslice"),std::string_view("pdeconverge"),
        std::string_view("basins"),std::string_view("lyapunovscan"),std::string_view("masssolve"),std::string_view("unitcheck"),std::string_view("mechanicsdae"),std::string_view("branchplot"),std::string_view("codifferential"),std::string_view("formlaplacian"),std::string_view("fieldprobe"),std::string_view("fieldslice"),std::string_view("structuralidentifiability"),std::string_view("intrinsicgeometry"),std::string_view("tensorcovariant"),std::string_view("charttransition"),std::string_view("chartatlas"),std::string_view("atlasgeometry"),std::string_view("atlastransition"),std::string_view("ndsolve"),std::string_view("ndinv"),std::string_view("ndlu"),std::string_view("meshclosest"),std::string_view("meshprobe"),std::string_view("meshcontains"),std::string_view("meshray"),std::string_view("meshslice"),std::string_view("saveplottemplate"),std::string_view("loadplottemplate"),std::string_view("linkcamera"),std::string_view("casnumeric"),
        std::string_view("petscsolve"),std::string_view("petscroot"),std::string_view("predictionbands"),std::string_view("propagateprediction"),std::string_view("profileinterval"),std::string_view("identifiability"),std::string_view("coveragefit"),
        std::string_view("cas"),std::string_view("caspent"),std::string_view("casdiff"),std::string_view("cassubs"),std::string_view("casreal"),std::string_view("cascomplex"),std::string_view("caspentnumeric"),std::string_view("casmatrix"),std::string_view("casmatmul"),std::string_view("caslinsolve"),std::string_view("casdet"),std::string_view("cascode")};
    return std::find(names.begin(),names.end(),name)!=names.end();
}
}
