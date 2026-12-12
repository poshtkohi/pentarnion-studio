#include "runtime/interpreter.hpp"
#include "algebra/pentarnion.hpp"
#include "ode/native_ode.hpp"
#include <chrono>
#include <cmath>
#include <filesystem>
#include <iostream>
namespace {
int checks=0,failures=0;
void require(bool value,const char* text){++checks;if(!value){++failures;std::cerr<<"FAIL: "<<text<<'\n';}}
void run(const std::string& source,const penta::runtime::ExecutionOptions& options,bool success=true,const char* code=""){
 auto r=penta::runtime::execute(source,{},options);require(r.ok()==success,"Discovery language accepted/rejected as expected.");
 if(r.ok()!=success){std::cerr<<source<<'\n';for(const auto& d:r.analysis.diagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';for(const auto& d:r.runtimeDiagnostics)std::cerr<<d.code<<": "<<d.message<<'\n';}
 if(*code)require(!r.runtimeDiagnostics.empty()&&r.runtimeDiagnostics.front().code==code,"Discovery failure preserves its diagnostic code.");
}
}
int main(){try{
 const auto dir=std::filesystem::temp_directory_path()/("penta-discovery-language-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
 penta::runtime::ExecutionOptions o;o.dataDirectory=dir;o.odeCacheDirectory=dir/"kernels";
 run("matrix d=pentdirections();assert(size(d)==[242,5]);assert(norm(sum(d.*d,2)-ones(242,1))<1e-12);",o);
 run("record a=searchinterval(-2,2,options(samples=7,method=\"uniform\",seed=42));record b=searchinterval(-2,2,options(samples=7,method=\"uniform\",seed=42));assert(a.values==b.values);record c=searchinterval(0,2,options(samples=3,method=\"linspace\"));assert(c.values==[0;1;2]);",o);
 run("ode F(t,pentarnion q,pentarnion v;pentarnion A,pentarnion B,real m){q'=v;v'=(A*q+B*(q*q))/m;}record p=discoverplan(F,zeros(1,10),options(parameters=options(A=searchset(pentdirections()),B=searchset(pentdirections()),m=1.0),positive_parameters=\"m\"));assert(p.runs==58564);assert(p.parameter_combinations==58564);assert(p.physical_coordinates==10);assert(p.within_budget==0);",o);
 const std::string joint="ode coupled(t,real x;real a,real b){x'=a*x+b;}";
 run("matrix d=searchrows([-1,8,5],[1,16,5],options(samples=8,seed=42));matrix s=searchrows([-1;8;5],[1;16;5],options(samples=8,seed=42));matrix q=searchrows([-1,8,5],[1,16,5],options(samples=8,seed=43));assert(d==s);assert(norm(d-q,\"fro\")>0);assert(size(d)==[8,3]);assert(d(:,3)==5*ones(8,1));for (sample_index=1:8) { assert(d(sample_index,1)>-1 && d(sample_index,1)<1); } for (stratum=0:7) { integer n=0; for (sample_index=1:8) { if (floor(d(sample_index,2)-8)==stratum) { n=n+1; } } assert(n==1); }",o);
 run(joint+"matrix d=searchrows([0,1],[0,4],options(samples=5,seed=24));record p=discoverplan(coupled,[0;1],options(parameter_rows=d));assert(p.runs==10);assert(p.parameter_combinations==5);assert(p.parameter_design==\"joint_rows\");",o);
 run("matrix invalid=searchrows([2,1],[1,2],options(samples=5));",o,false,"R2050");
 run(joint+"record p=discoverplan(coupled,[0;1],options(parameter_rows=[0,3;0,1;0,2],positive_parameters=\"b\"));assert(p.runs==6);assert(p.parameter_combinations==3);assert(p.parameter_design==\"joint_rows\");assert(p.parameters==[0,3;0,3;0,1;0,1;0,2;0,2]);",o);
 run(joint+"record a=discover(coupled,[0],options(parameter_rows=[0,3;0,1;0,2],threads=1,t1=1.0,sample_step=0.1,checkpoint=\"rows.json\"));record b=discover(coupled,[0],options(parameter_rows=[0,3;0,1;0,2],threads=2,t1=1.0,sample_step=0.1,checkpoint=\"rows.json\",resume=1));assert(a.runs==3);assert(b.restored==3);assert(a.states==b.states);assert(norm(a.states-[3;1;2])<1e-8);",o);
 run(joint+"record p=discoverplan(coupled,[0],options(parameter_rows=[1;2]));",o,false,"R2050");
 run(joint+"record p=discoverplan(coupled,[0],options(parameter_rows=[1,2],parameters=options(a=1.0,b=2.0)));",o,false,"R2050");
 const std::string verification=joint+R"(
     record screen=discover(coupled,[0],options(parameter_rows=[0,3;0,1;0,2],
         gammas=[0,1],t1=.02,sample_step=.01,threads=2));
 )";
 run(verification+R"(
     record partitioned=verifyexperiment(coupled,screen,[6,2,4],options(horizons=[.04,.08],
         batch_size=2,spare_workers=1,threads=2));
     record ordinary=verifyexperiment(coupled,screen,[6,2,4],options(horizons=[.04,.08],threads=1));
     assert(partitioned.completed==6 && partitioned.status=="completed");
     assert(partitioned.run_ids==[6;2;4;6;2;4] && partitioned.tier_ids==[1;1;1;2;2;2]);
     assert(partitioned.gammas==[1;0;1;1;0;1] && partitioned.states==ordinary.states);
     assert(partitioned.source_request_hash==screen.request_hash);
     record replay=verifyrun(coupled,partitioned,4);
     assert(replay.run_id==6 && replay.gamma==1 && abs(replay.values(end,1)-.16)<1e-8);
     record empty=verifyexperiment(coupled,screen,[],options(allow_empty=1,horizons=[.04,.08]));
     assert(empty.rows==0 && empty.selected==0 && empty.tiers==2 && empty.status=="completed");
     assert(empty.completed==0 && empty.threads_used==0 && numel(empty.status_codes)==0);
     assert(empty.source_request_hash==screen.request_hash && empty.request_hash!="");
 )",o);
 run(verification+"record r=verifyexperiment(coupled,screen,[]);",o,false,"R2052");
 run(verification+"record r=verifyexperiment(coupled,screen,[],options(allow_empty=1,horizons=[.001,.002]));",o,false,"R2052");
 run(verification+"record r=verifyexperiment(coupled,screen,[],options(allow_empty=1,checkpoint=\"empty-verify.json\"));",o,false,"R2052");
 run(verification+"record r=verifyexperiment(coupled,screen,[1,2],options(batch_size=1,checkpoint=\"grouped-verify.json\"));",o,false,"R2052");
 require(!std::filesystem::exists(dir/"empty-verify.json")&&!std::filesystem::exists(dir/"grouped-verify.json"),
     "Empty and partitioned verification never write checkpoint ledgers.");
 const std::string oscillator="ode oscillator(t,real x,real v;real frequency){x'=v;v'=-frequency*x;}";
 run(oscillator+"record r=odeensemble(oscillator,[1,0;2,0],options(parameters=options(frequency=searchset([1,4])),threads=4,t1=7.0,sample_step=0.02,max_native_operations=10000000));assert(r.runs==4);assert(r.completed==4);assert(r.prepared_models==1);record a=discoverstatus(r,1);assert(a.run_id==1);assert(a.initial==[1,0]);record b=experimentrun(oscillator,r,3,options(rtol=1e-10,atol=1e-12));assert(b.cache_hit==1);assert(abs(b.values(end,1)-cos(14))<1e-7);",o);
 run("ode contract(t,real x){x'=-x;}record r=discover(contract,[1;2],options(t1=1.0,sample_step=0.1,checkpoint=\"resume.json\",threads=1));record s=discover(contract,[1;2],options(t1=1.0,sample_step=0.1,checkpoint=\"resume.json\",threads=4,resume=1));assert(s.restored==2);assert(r.states==s.states);record a=discoverstatus(r,2);assert(size(a.parameters)==[0,0]);",o);
 run("ode contract(t,real x){x'=-x;}record r=discover(contract,[1;2],options(t1=1.0,max_native_operations=1));",o,false,"R1005");
 run("ode stretch(t,real x){x'=x;}record r=discover(stretch,[0.01],options(method=\"erk\",t1=5.0,transient=0.4,sample_step=0.13,chaos_screen=1,stretch_windows=4,stretch_step=0.73,stretch_minimum=0.2,return_tolerance=0.001,escape_radius=20.0));assert(r.settings.chaos_screen==1);assert(r.status_codes(1)==1);assert(r.stretch_available(1)==1);assert(r.stretch_positive_windows(1)==4);assert(abs(r.stretch_scores(1)-1)<1e-6);assert(abs(r.stretch_exponents(1)-1)<1e-6);",o);
 run("ode stretch(t,real x){x'=x;}record r=discoverplan(stretch,[0.01],options(method=\"bdf\",chaos_screen=1));",o,false,"R2050");
 run(oscillator+"record r=discover(oscillator,[1,0],options(parameters=options(frequency=0.0),positive_parameters=\"frequency\"));",o,false,"R2050");
 run("record r=searchinterval(0,1,options(samples=10));",o,false,"R2050");
 run("ode p(t,pentarnion q){q'=-q;}record r=discover(p,[1,2,3,4,5],options(gammas=[0,1],t1=0.1,sample_step=0.01));assert(r.runs==2);assert(r.states(1,:)==r.states(2,:));record s=experimentrun(p,r,1);assert(s.gamma==0);assert(s.coordinates==5);",o);
 run("ode growth(t,real x){x'=x;}record r=discover(growth,[1;2],options(t1=1.0,sample_step=0.1));record disabled=exportexperiment(growth,r,options(enabled=0,directory=\"disabled\",ids=[1]));assert(disabled.written==0);record saved=exportexperiment(growth,r,options(directory=\"selected\",ids=[2],kinds=\"series,norm\",width=640,height=480,maximum_images=2));assert(saved.written==2);record resumed=exportexperiment(growth,r,options(directory=\"selected\",ids=[2],kinds=\"series,norm\",width=640,height=480,maximum_images=2,resume=1));assert(resumed.restored==2&&resumed.written==0);record ranked=exportexperiment(growth,r,options(directory=\"ranked\",top_n=1,sort_by=\"maximum_norm\",width=640,height=480));assert(ranked.written==1);",o);
 require(!std::filesystem::exists(dir/"disabled"),"Disabled image export creates no directory.");
 require(std::filesystem::exists(dir/"selected/candidate-run-000002-series.png")&&std::filesystem::exists(dir/"selected/candidate-run-000002-norm.png"),"Selected run and selected kinds are saved natively.");
 require(!std::filesystem::exists(dir/"selected/candidate-run-000001-series.png")&&!std::filesystem::exists(dir/"selected/candidate-run-000002-trajectory2.png"),"Unselected runs and plot kinds are absent.");
 require(std::filesystem::exists(dir/"ranked/candidate-run-000002-series.png"),"Top-N ranking uses deterministic scores and IDs.");
 require(std::filesystem::exists(dir/"selected/candidate-exports.json"),"Independent versioned export ledger accompanies images.");
 {
  auto replayOptions=o;replayOptions.maxOperations=8000;
  const std::string source="ode fast(t,real x,real y){x'=-100*y;y'=100*x;}record e=discover(fast,[1,0],options(t1=1.0,sample_step=.1,rtol=1e-10,atol=1e-12));";
  run(source+"record selected=experimentrun(fast,e,1);assert(selected.native_operations>8000);",replayOptions);
  run(source+"record selected=experimentrun(fast,e,1,options(max_native_operations=1));",replayOptions,false,"R1005");
 }
 run("record p=provenance();assert(p.version==1);assert(p.scientific.precision_bits==53);assert(p.scientific.integer_bits==64);record r=researchrecord(\"test\",options(value=2.0),options(units=\"s\"));saveanalysis(\"research.json\",r);record restored=loadanalysis(\"research.json\",r);assert(restored.data.value==2.0);assert(restored.settings.units==\"s\");assert(restored.provenance.scientific.source_hash==p.scientific.source_hash);",o);
 {
  penta::runtime::InterpreterSession session;
  require(session.submit("pentarnion original=1+i;").ok(),"Existing console context is initialized.");
  require(session.submit("use_algebra(\"A_gamma\",gamma=0);clear original;pentarnion other=j;").status==penta::runtime::ExecutionStatus::RuntimeError,"Partial clear cannot change an existing algebra context.");
  require(session.submit("use_algebra(\"A_gamma\",gamma=0);clear;pentarnion original=1+j;").ok(),"A checked leading full clear allows an explicit context reset.");
  const auto failed=session.submit("use_algebra(\"A_gamma\",gamma=0.5);clear;pentarnion replacement=k;error(\"deliberate context rollback\");");
  require(failed.status==penta::runtime::ExecutionStatus::RuntimeError,"Failed context-changing submission reports its error.");
  require(session.submit("assert(norm2(original-(1+j))==0);").ok(),"A failed context reset restores previous values and context together.");
  require(session.submit("matrix components=[1,2];assert(components(2)==2);").ok(),"Preexisting components array identifiers remain compatible.");
 }
 // Independent ordered-algebra reference and exact ordered work identity.
 const auto analysis=penta::language::analyse("ode force(t,pentarnion q,pentarnion v,pentarnion W,pentarnion V,pentarnion C;pentarnion A,pentarnion B,real m){q'=v;v'=(A*q+B*(q*q))/m;W'=(A*q+B*(q*q))*v;V'=v*(A*q+B*(q*q));C'=(A*q+B*(q*q))*v-v*(A*q+B*(q*q));}");
 require(analysis.ok(),"Checked full-coordinate force/work model.");
 if(analysis.ok()){
  penta::ode::NativeOptions native;native.cacheDirectory=dir/"kernels";penta::ode::PreparedModel model(*analysis.program.statements.front().ode,native);
  std::vector<double> initial{.1,.2,-.1,.05,.15,.2,-.1,.25,.1,-.05};initial.resize(25,0);std::vector<double> parameters{.1,.2,-.1,0,.05,.03,-.1,.2,-.05,.1,1.7};
  using namespace penta::algebra;
  auto element=[](const std::vector<double>& v,std::size_t offset){return Pentarnion(Context(1),{v[offset],v[offset+1],v[offset+2],v[offset+3],v[offset+4]});};
  const auto q=element(initial,0),v=element(initial,5),A=element(parameters,0),B=element(parameters,5);const auto force=add(multiply(A,q),multiply(B,multiply(q,q)));const auto rhs=model.evaluate(1,0,initial,parameters,native).rhs;
  for(std::size_t k=0;k<5;++k)require(std::abs(rhs[k+5]-force.coefficients()[k]/1.7)<1e-14,"Compiled grouped force matches independent algebra.");
  penta::ode::SolveOptions s;s.t1=.2;s.sampleStep=.01;s.rtol=1e-11;s.atol=1e-13;const auto solved=model.solve(1,initial,parameters,s,native);std::vector<double> last(solved->values.end()-25,solved->values.end());
  const auto vt=element(last,5),W=element(last,10),V=element(last,15),C=element(last,20);const auto delta=scale(subtract(multiply(vt,vt),multiply(v,v)),1.7);
  const auto total=subtract(add(W,V),delta),corrected=subtract(W,scale(add(delta,C),.5));double error=0,correction=0;for(std::size_t k=0;k<5;++k){error+=std::abs(total.coefficients()[k])+std::abs(corrected.coefficients()[k]);correction+=std::abs(C.coefficients()[k]);}
  require(error<1e-8,"Ordered work includes the noncommuting correction.");require(correction>1e-5,"Noncommuting test genuinely exercises the commutator.");
 }
}catch(const std::exception& e){++failures;std::cerr<<e.what()<<'\n';}
std::cout<<checks<<" discovery language/work checks, "<<failures<<" failures\n";return failures?1:0;}
