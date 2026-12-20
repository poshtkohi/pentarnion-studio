#pragma once
#include <algorithm>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace penta::runtime::help {
struct Entry {std::string_view names,summary,usage,details;};
inline const std::vector<Entry>& entries() {
    static const std::vector<Entry> data{
        {"gamma|rgamma|loggamma|digamma","Evaluate Gamma functions and the digamma function.",
            R"(real g=gamma(5); real d=digamma(1); display(g,d);)",
            "Evaluate on supported real, complex or algebra-valued inputs, retaining the original numeric representation. Nonrepresentable values, poles, unsupported branches and unavailable providers produce diagnostics. See the Special Functions toolbox."},
        {"zeta|hurwitzzeta|hurwitz_zeta","Evaluate Riemann and Hurwitz zeta.",
            R"(display(zeta(2),hurwitzzeta(1,2));)",
            "In hurwitzzeta(a,x), a is a positive real shift. Values at singularities are rejected. For supported high-precision complex rectangles use symadvanced special_function_enclosure."},
        {"erf|erfc|erfi|erfcx","Evaluate error and scaled error functions.",
            R"(display(erf(0.5),erfc(0.5),erfi(0.5),erfcx(0.5));)",
            "The functions have real coefficients and can be extended to supported algebra elements. Complex and provider support varies by family. erfcx is exp(x*x)*erfc(x), evaluated in scaled form where supported."},
        {"sinpi|cospi|sincpi","Evaluate scaled trigonometric functions.",
            R"(display(sinpi(0.5),cospi(1),sincpi(0));)",
            "These are sin(pi*x), cos(pi*x) and sin(pi*x)/(pi*x), with sincpi(0)=1."},
        {"fresnels|fresnelc|fresnel_s|fresnel_c","Evaluate the normalized Fresnel integrals.",
            R"(display(fresnels(0.5),fresnelc(0.5));)",
            "Integrate sin(pi*t*t/2) or cos(pi*t*t/2) from zero to the argument. Additional complex evaluations may require the optional FLINT provider."},
        {"airyai|airybi|airy_ai|airy_bi","Evaluate the two standard Airy functions.",
            R"(display(airyai(0),airybi(0));)",
            "Accept the documented real or complex argument domains and supported algebra functional calculus."},
        {"besselj|bessely|besseli|besselk|bessel_j|bessel_y|bessel_i|bessel_k","Evaluate Bessel and modified Bessel functions.",
            R"(display(besselj(0,1),bessely(0,1),besseli(0,1),besselk(0,1));)",
            "The first argument is the real order nu. The value argument comes last. Branch cuts or poles restrict some complex inputs. Arrays apply the function entry by entry with the same scalar order."},
        {"hypergeometric0f1|hypergeometric1f1|hypergeometric2f1|tricomi|dilog|hypergeometric_0f1|hypergeometric_1f1|hypergeometric_2f1|tricomi_u","Evaluate hypergeometric and related functions.",
            R"(display(hypergeometric2f1(1,1,2,0.5),tricomi(1,2,1),dilog(0));)",
            "Use hypergeometric0f1(b,x), hypergeometric1f1(a,b,x), hypergeometric2f1(a,b,c,x), tricomi(a,b,x) and dilog(x). Parameters are real scalars. Respect singular lower parameters and the documented principal branches."},
        {"beta|gammainc|gammaincc|betainc","Evaluate beta and normalized incomplete gamma and beta functions.",
            R"(display(beta(2,3),gammainc(2,1),gammaincc(2,1),betainc(2,3,0.5));)",
            "Use positive real shape parameters first. gammainc(a,x) and gammaincc(a,x) return the normalized lower P and upper Q. betainc(a,b,x) returns the normalized lower I; real x is in [0,1]."},
        {"ellipk|ellipe|ellipf|ellipeinc","Evaluate complete and incomplete elliptic integrals.",
            R"(display(ellipk(0),ellipe(0),ellipf(0,0.5),ellipeinc(0,0.5));)",
            "Use elliptic parameter m, not its square root. The incomplete calls take real m in [0,1] followed by angular amplitude phi in radians. The complete first-kind integral is singular at m=1."},
        {"jacobisn|jacobicn|jacobidn","Evaluate the three Jacobi elliptic functions.",
            R"(display(jacobisn(0.5,0.25),jacobicn(0.5,0.25),jacobidn(0.5,0.25));)",
            "The legacy signature is argument u then real parameter m, with m in [0,1]. Exact symbolic argument derivatives exist for fixed m. See the Special Functions toolbox for numerical algebra lifts."},
        {"legendre|chebyshevt|chebyshevu|hermite|laguerre","Evaluate ordinary orthogonal polynomials.",
            R"(display(legendre(2,0.5),chebyshevt(3,0.5),chebyshevu(2,0.5),hermite(2,0.5),laguerre(2,0.5));)",
            "Supply integer degree n (0..10000) before the value. Hermite uses the physicists' convention; Laguerre uses the ordinary unassociated polynomial family. Supported algebra evaluation retains the multiplication law."},
        {"sequence|seq_size|seq_get|seq_set|seq_push|seq_push_front|seq_peek|seq_pop|seq_pop_back",
            "Create and update typed arrays, lists, stacks, queues, deques, priority queues and rings.",
            R"(record jobs=sequence("queue", ""); jobs=seq_push(jobs,"fit"); display(seq_peek(jobs)); jobs=seq_pop(jobs);)",
            "Use the prototype to specify the element type and an optional integer capacity. Arrays and rings require capacity. Indices start at 1. Updates return a replacement. Priority queues use seq_push(queue,value,priority) and take the smallest priority first."},
        {"bytes_hex|bytes_from_hex","Convert typed byte buffers to and from hexadecimal.",
            R"(record bytes=bytes_from_hex("caf0"); bytes=seq_push(bytes,255); display(bytes_hex(bytes));)",
            "The input must contain pairs of hex digits. Values are integers from 0 through 255. Use sequence with kind bytes to create an empty buffer."},
        {"bitset_new|bitset_get|bitset_set|bitset_count|bitset_combine","Store and combine compact Boolean masks.",
            R"(record active=bitset_new(100); boolean marked=true; active=bitset_set(active,3,marked); display(bitset_count(active));)",
            "Use 1-based positions. Combine equal lengths with union, intersection, difference, or xor."},
        {"keyed|keyed_put|keyed_add|keyed_get|keyed_values|keyed_contains|keyed_count|keyed_keys|keyed_range|keyed_remove|set_combine",
            "Work with dictionaries, ordered maps, multimaps, sets and multisets.",
            R"(record counts=keyed("sorted_map","",0); counts=keyed_put(counts,"model",4); assert(keyed_get(counts,"model")==4);)",
            "Use integer or string keys. Maps need an additional value prototype. Use keyed_put for maps and keyed_add for sets. keyed_range returns a typed list of distinct keys in a closed interval. set_combine supports union, intersection, and difference."},
        {"struct_schema|struct_new|struct_set","Define and use a named record with checked fields.",
            R"(record spec=struct_schema("Experiment",options(id=0)); record exp1=struct_new(spec,options(id=3)); display(exp1.value.id);)",
            "Define fields with prototypes, read via .value and use struct_set with an options record to replace selected fields."},
        {"variant_schema|variant_new|variant_tag|variant_get|enum_schema|enum_value|enum_label","Use named choices and tagged values.",
            R"(record status=variant_schema("Status",options(found=0,reason="")); record v=variant_new(status,"found",3); assert(variant_get(v,"found")==3);)",
            "Variants carry one checked payload. Pass a literal tag to variant_get and check the active tag with variant_tag. Enums store a choice and use enum_label to read it."},
        {"option_some|option_none|option_has|option_get|result_ok|result_error|result_is_ok|result_get|result_get_error",
            "Represent optional data and explicit success or error outcomes.",
            R"(record value=option_some(4); if(option_has(value)){display(option_get(value));})",
            "Use a prototype for an absent option or the inactive result branch. Check the active branch before extracting its value."},
        {"table_column|table_create|table_get|table_set|table_rows","Store named typed columns with explicit missing cells.",
            R"(record T=table_create(options(value=table_column("real",[1,0,3],[0,1,0]))); record cell=table_get(T,"value",2); assert(cell.missing);)",
            "Use real, integer, boolean, string, or pentarnion columns. A mask flag of 1 marks a missing cell. table_rows can reorder or repeat rows."},
        {"tree_create|tree_add|tree_children|tree_parent|tree_subtree|tree_set_parent|tree_value|tree_set_value",
            "Create a checked rooted tree and traverse or update it by node ID.",
            R"(record nodes=tree_create([0,1,1],[10,20,30]); assert(tree_parent(nodes,3)==1);)",
            "Use parent ID zero at the root. Each node has an optional real value. tree_subtree includes the selected node, and parent edits check for cycles."},
        {"trie_create|trie_insert|trie_remove|trie_contains|trie_prefix|trie_key","Index UTF-8 keys for membership and prefix search.",
            R"(record names=trie_create(); names=trie_insert(names,"sample"); record hits=trie_prefix(names,"sam"); display(trie_key(hits,1));)",
            "Prefix searches return count and truncated. Read matching strings in sorted order with trie_key."},
        {"interval_index|interval_query|interval_insert|interval_remove","Index closed intervals and query overlaps.",
            R"(record regions=interval_index([0,2;5,8]); display(interval_query(regions,1));)",
            "Store each [lower,upper] pair on a row. Query a point or closed range. Insertion and removal preserve the other IDs."},
        {"spatial_index|spatial_query|spatial_nearest|spatial_box|spatial_insert|spatial_remove",
            "Find points by radius, nearest distance, or bounding box in up to eight dimensions.",
            R"(record points=spatial_index([0,1;2,3]); record near=spatial_nearest(points,[0,0]); display(near.ids);)",
            "Use one point per row. Distance queries return IDs and Euclidean distances. Insertions and removals preserve other IDs."},
        {"disjoint_set|disjoint_find|disjoint_union|disjoint_connected|disjoint_groups","Track connected components using disjoint sets.",
            R"(record groups=disjoint_set(4); groups=disjoint_union(groups,1,4); assert(disjoint_connected(groups,1,4));)",
            "Start with n singleton elements. Merging returns a replacement. Group queries return one representative ID per element."},
        {"uicapabilities","Report controls and movie features for the current host.",
            "record caps=uicapabilities(); display(caps.available,caps.player,caps.avi,caps.png,caps.mp4,caps.trajectory_movies);",
            "Queries availability without loading the provider. GUI hosts expose playback and worksheet inline controls. Check mp4 before requesting that format."},
        {"uipanel","Declare an optional toolbox control panel.",
            R"(record p=uipanel("study",41,options(placement="auto",persist=true,theme="paper",accent="#147D75",title="Study"));)",
            "Start with an existing figure. Auto places controls inline in a worksheet or in the figure for a script. Use studio, paper or graphite for theme, a #RRGGBB accent, and an optional display title. See the Interactive Controls and Animation toolbox guide."},
        {"uislider","Bind a real or integer variable to a slider.",
            R"(uislider(p,"gain",gain,options(label="Gain",min=0,max=2,step=0.1,update="release"));)",
            "Use a bare writable binding. Drag can run during movement, release commits on release, and run stages until Run. Enter ordered bounds and a positive step."},
        {"uicheckbox","Bind a Boolean variable to a checkbox.",
            R"(uicheckbox(p,"overlay",overlay,options(label="Overlay",update="change"));)",
            "Choose change to commit immediately or run to stage the value."},
        {"uidropdown","Bind a string or integer variable to a choice list.",
            R"(uidropdown(p,"word",word,options(left="left",right="right"),options(label="Product"));)",
            "The choice IDs map to distinct typed payloads. The optional labels record maps the same IDs to display names."},
        {"uibutton","Add a momentary action or a Run button.",
            R"(uibutton(p,"apply",options(label="Run",role="run"));)",
            "Use role=action for a distinct action. The overload with a writable integer before the options counts accepted clicks."},
        {"uion","Connect a named Studio function to a panel or control.",
            R"(uion(p,@draw_gain); uion(p,"apply",@draw_gain);)",
            "The function returns void. Its typed parameter names match control keys. A per-control handler overrides the default for that event."},
        {"uishow","Validate and attach a configured control panel.",
            "uishow(p);","Add the controls and handlers before showing. A worksheet can reapply compatible saved values."},
        {"uirun","Commit staged values and execute the panel Run action.",
            "uirun(p);","Uses the same Run action as the displayed panel."},
        {"uiclose","Detach the panel and retire its live handle.",
            "uiclose(p);","Create a new panel to register fresh bindings."},
        {"moviecreate","Create a captured or sampled trajectory movie from an existing figure.",
            "record movie=moviecreate(42,options(fps=12,max_frames=24));",
            "For captured figures use moviecapture after drawing. For on-demand trajectory playback, use moviecreate(fig,options(times=t,tracks=[xyz1,xyz2],fps=12,duration_seconds=500,trail_time=8.5)). Supply saved times and one row per time with three real coordinates per body. Optional reference_tracks supplies comparison paths. The requested duration is independent of saved model times."},
        {"moviecapture","Capture one complete figure frame in command order.",
            "integer n=moviecapture(movie);",
            "Capture after drawing and setting the camera. The frame index starts at one."},
        {"movieinfo","Read frame count, frame rate, duration and player state.",
            "record state=movieinfo(movie); display(state.frames,state.duration_seconds);",
            "For 24 captured frames at 12 fps, the duration is two seconds. display_time is the start time of the selected frame. Trajectory playback duration is set when you create the movie."},
        {"movieplay","Play a recording in the desktop preview.",
            "movieplay(movie);","Check uicapabilities().player in scripts that also run headlessly."},
        {"moviepause","Pause the recording preview.",
            "moviepause(movie);","Playback changes the recorded view independently of calculation."},
        {"movieseek","Seek to a one-based recorded frame.",
            "movieseek(movie,12);","Use movieinfo to inspect the frame count before seeking."},
        {"figcamera","Set a figure subplot's view angles in degrees.",
            R"(figcamera(42,1,options(azimuth=-45,elevation=30));)",
            "Set the camera before moviecapture to include the new view in the frame."},
        {"movieexport","Export recorded frames to AVI, H.264 MP4 or a numbered PNG sequence.",
            R"(record saved=movieexport(movie,"wave.avi",options(format="avi",width=640,height=360,fps=12));)",
            "Use format=\"mp4\" with an .mp4 filename and even dimensions when uicapabilities().mp4 is true. For format=\"png\", give a destination directory. Choose overwrite only when you intend to replace a destination."},
        {"movieclose","Close a recording and release its frames.",
            "movieclose(movie);","The original scientific figure remains available."},
        {"mltreeplan|mlpagematmul|ranker_data|ranker_compare|mlcontext", "Train a model over ordered expression trees.",
            R"HELP(record inputs=ranker_data("A_gamma_v1","heldout");)HELP",
            "mltreeplan validates one-based nodes, ordered children, tokens and signed roots. mlpagematmul uses the last two matrix axes and broadcasts earlier dimensions. The ordered-identity-ranker.p example authors its own composition in Studio, compares budget-matched rankings and writes portable evidence."},
        {"identity_fixture|identity_verify|identity_load|identity_save", "Inspect exact ordered identity evidence.",
            R"HELP(record verification=identity_fixture("quaternion","associator");
display(verification.status);)HELP",
            "Proven, disproved and unresolved evidence retain the original claim and algebra. A bounded multilinear basis search proves only a complete set of zero residuals. A single exact nonzero basis witness disproves the stated equality."},
        {"lean_info|lean_export|lean_check", "Replay exact ordered algebra evidence in Lean.",
            R"HELP(record evidence=identity_fixture("quaternion","associator");
record proof=lean_check(evidence);
display(proof.status,proof.polarity);)HELP",
            "The optional checker accepts typed cubic multilinear evidence and uses the private Lean bundle independently of ML. Lean export writes a readable theorem and expected proposition. Checks distinguish absent, unsupported, invalid, timeout, cancelled and audited outcomes."},
        {"mltensor|mlinfo|mldevices|mlto|mlhost|mlsync", "Create, inspect and transfer optional ML tensors.", R"HELP(mltensor sample=mltensor([2,7,1;4,3,6],options(device="cpu",dtype="float64"));
display(mlinfo(sample));
matrix recovered=mlhost(sample);
assert(recovered(2,3)==6);)HELP",
            "Install either the CPU or CUDA ML profile. A tensor has a resolved device, a dtype, a logical rank and shape, and optionally a frozen entry algebra. The default device is cpu. auto selects CUDA device zero when available. An explicit cuda:N request requires that device. mldevices reports available devices. mlhost explicitly copies to Studio and mlsync waits for work on the current device."},
        {"mladd|mlmul|mlscale|mlmatmul|mlreshape|mlsum|mlmean", "Run operations on the tensor's current device.", R"HELP(mltensor a=mltensor([1,2;3,4],options(device="cpu"));
mltensor b=mltensor([2,0;1,2],options(device="cpu"));
matrix product=mlhost(mlmatmul(a,b));
assert(product(2,1)==10);)HELP",
            "Floating operands must share their dtype and device. mladd and mlmul broadcast trailing logical dimensions and act on coefficients. mlmatmul multiplies compatible rank-two real-coordinate matrices. mlreshape keeps the logical entry count. Reductions accept a one-based axis and an optional 0 or 1 to keep that axis. With no axis they reduce all logical entries, preserving a frozen coefficient axis. Int64 and bool support exact recovery, transfer and reshape."},
        {"mlalgmul|mlcoords|mlwrap|coordinate_mse", "Differentiate ordered products of resident algebra entries.", R"HELP(algebra H=builtin_algebra("quaternion");
mltensor x=mltensor(H.i,options(device="cpu",dtype="float64"));
mltensor y=mltensor(H.j,options(device="cpu",dtype="float64"));
mltensor product=mlalgmul(x,y);
display(mlhost(mlcoords(product),"tensor"));)HELP",
            "Match the frozen algebra, basis, gamma, device and dtype. mlalgmul broadcasts sample axes and preserves each product grouping. mlcoords exposes the last basis-coordinate axis to resident real operations. mlwrap(coords,witness) takes frozen algebra metadata from a witness tensor. mlscale(theta,x) supports a rank-zero trainable real theta. coordinate_mse averages squared differences across all samples and coordinates. See docs/ml-differentiable-algebra.md and the bracket-field-fit.p example."},
        {"mlbuild|mlinput_like|mlparameter|mlconstant|mlparams", "Bind a checked Studio function as an immutable trainable model.", R"HELP(function mltensor affine(mltensor x,mltensor w){return mlmatmul(x,w);}
mltensor x=mltensor([1.0;2.0]);
mltensor w=mltensor([0.0]);
mlmodel model=mlbuild(@affine,options(x=mlinput_like(x,options(variable_batch=1)),w=mlparameter(w)));
display(mlparams(model));)HELP",
            "Every typed forward argument needs a matching name in the binding record. Use mlinput_like to set the expected rank and shape, mlparameter for a trainable weight, and mlconstant for a frozen tensor. Use options(variable_batch=1) for a variable leading sample extent. See docs/ml-training.md and examples/machine-learning/ml-training."},
        {"mlsub|mltanh|mlrelu|mlmse|mlbce_logits", "Apply differentiable ML operations on the resident device.", R"HELP(mltensor logits=mltensor([1000.0;-1000.0]);
mltensor target=mltensor([1.0;0.0]);
mltensor loss=mlbce_logits(logits,target);
display(mlhost(loss,"scalar"));)HELP",
            "Loss functions require identical prediction and target shapes, dtypes and devices. mlmse returns mean squared error and mlbce_logits evaluates stable binary cross entropy directly from logits. Other operations include subtraction, hyperbolic tangent and ReLU. See docs/ml-training.md."},
        {"mlvaluegrad|mlstep", "Calculate fresh named gradients and apply an immutable optimizer step.", R"HELP(function mltensor objective(mltensor w){
    mltensor twice=mladd(w,w);
    return mlmul(twice,twice);
}
mltensor w=mltensor(3.0);
record p=options(w=w);
record result=mlvaluegrad(@objective,p,options());
record updated=mlstep(p,result.gradients,options(optimizer="sgd",learning_rate=.1));
display(mlhost(updated.params.w,"scalar"));)HELP",
            "Bind typed tensor arguments by name using parameter and batch records. Return a rank-zero real floating tensor. The result reports loss, gradients, and used flags. An unused parameter has no gradient entry. Use the returned state and params on the next Adam step to preserve its moments. See docs/ml-training.md."},
        {"mlfit|mlpredict|mlistraining", "Train with seeded mini-batches and predict with an independent model snapshot.", R"HELP(record fitted=mlfit(model,options(x=data),targets,options(epochs=6,batch_size=3,
    seed=42,shuffle=1,optimizer="adam",loss="mse",learning_rate=.05));
mltensor predicted=mlpredict(fitted.model,options(x=data));)HELP",
            "Pass named model inputs and a matching target tensor. Select mse, bce_logits, coordinate_mse for matching algebra tensors, or a typed two-tensor custom loss. Use validation_inputs and validation_targets for held-out data. The report contains the new model and metrics. mlistraining exposes execution mode inside a checked callback. See examples/machine-learning/ml-training."},
        {"mlsave|mlload", "Save a trained model and reload against its checked source.", R"HELP(mlsave(model,"fit.model.json");
mlmodel restored=mlload(@forward,"fit.model.json",options(device="cpu"));)HELP",
            "The file retains the input schema, named weights, constants and architecture fingerprint. Use the same checked forward source to reload. Fit checkpoints additionally retain optimizer and sampler progress and can resume after the last completed step. See docs/ml-training.md."},

        {"parfor", "Run independent iterations with checked disjoint outputs.", R"HELP(matrix values=zeros(4,1);
parfor (idx=1:4, options(workers=2,schedule="guided",grain=1)) {
    values(idx)=idx*idx;
}
display(values);)HELP",
            "Each iteration has private locals and a snapshot of its inputs. Use an integer range to write a preallocated real, Pentarnion or qualified algebra matrix, or a typed tensor. A linear selector such as values(idx) gives each iteration unique cells. A parallel output cannot also be read inside the loop. continue skips one iteration. Use a serial loop for break or for an early function return."},
        {"parmap|taskbatch|parat|parcount|parvalues|parvalues_exact|parstatus|parnext|parbatchinfo", "Map typed callbacks and inspect indexed task results.", R"HELP(function real square_value(real value){return value*value;}
taskbatch<real> squares=parmap(@square_value,1:4,options(workers=2,error="collect"));
display(parvalues(squares));
display(parat(squares,2));)HELP",
            "Pass a range or vector. Use options(axis=\"rows\") for a matrix-row callback. Scheduling can be static, dynamic or guided. grain sets the chunk size and error selects stop or collect. parat preserves each result's type and schema. parstatus returns the state and completion sequence. parnext(batch[,afterCompletion]) reports the one-based index of the next recorded completion, or zero when exhausted. parvalues gathers numeric and algebra scalars into a matrix in input order. Integers that cannot fit exactly in a real matrix require parvalues_exact, which gathers machine integers into a bigint tensor and also supports complex and precision scalar tensors. parbatchinfo summarizes the completed batch worker grant, observed peak and retained payload."},
        {"parfilter|parfilter_exact|parfold|parscan|parscan_batch|parscan_exact", "Filter in input order and reduce or scan with an explicit grouping.", R"HELP(matrix selected=parfilter(@(integer entry)=>entry>2,1:5);
taskbatch<integer> squares=parmap(@(integer entry)=>entry*entry,1:5);
integer total=parfold(@(integer left,integer right)=>left+right,squares,0,options(mode="ordered"));)HELP",
            "parfilter evaluates one integer predicate per item and returns the selected inputs in their original order. parfold combines a typed result batch using a compatible initial value and a two-argument function. Use ordered when changing grouping changes the result, including nonassociative products and sensitive floating-point calculations. The initial value starts on the left for ordered and on the right for ordered_right. fixed_tree uses adjacent pairing. fast requires reorder=1 to permit regrouping and permutation. parscan builds inclusive or exclusive prefixes; associative=1 opts into a parallel grouping while preserving operand order. Use parscan_batch for matrix prefixes or parscan_exact for exact scalars."},
        {"parmap_async|parreceive|parstreaminfo|parclose", "Consume a bounded stream of typed completions.", R"HELP(stream<integer> results=parmap_async(@(integer n)=>n*n,1:4,options(queue=2));
for (irow=1:4) {
    record item=parreceive(results);
    if(item.state=="succeeded"){display(item.row,item.value);}
}
parclose(results);)HELP",
            "Receive completions in arrival order with one-based row, state, value on success, and an original diagnostic on failure. Timeout and exhaustion are separate. The owner may close a full stream. An optional checkpoint=\"name.json\" commits groups of consumed completions with checkpoint_every; a resumed stream skips committed rows and reports their count through parstreaminfo."},
        {"parlimits", "Set independent parallel work budgets for this execution.", R"HELP(parlimits(options(rows=10000,solves=10000,operations=25000000,admissions=16));
taskbatch<integer> rows=parmap(@(integer idx)=>idx,1:10000,options(workers=2,grain=16));
assert(parcount(rows)==10000);)HELP",
            "rows bounds logical inputs per parallel collection; solves counts ordinary native ODE calls in the whole execution. admissions bounds scheduler task submissions independently, with separate queue limits. An option raises or lowers only the named allowance for the current foreground script or cell. Call parlimits() to read current limits."},
        {"parcheckpoint", "Resume an independent mapping from a checkpoint.", R"HELP(function real square_value(real value){return value*value;}
taskbatch<real> squares=parcheckpoint(@square_value,1:4,"squares.json",options(workers=2));
display(parvalues(squares));)HELP",
            "Use this call only for independent, replay-safe computations. Calling it again with compatible callback code and the same inputs resumes the completed items from the supplied checkpoint, then evaluates the remaining items. Use ordinary parmap for a calculation that does not require a checkpoint."},
        {"taskgroup|spawn|future|await|taskinfo|cancel", "Run typed tasks with scoped lifetime and inspect progress.", R"HELP(function integer square_value(integer value){return value*value;}
taskgroup {
    future<integer> pending=spawn(@square_value,9);
    record state=taskinfo(pending);
    integer result=await(pending);
    display(result);
})HELP",
            "spawn takes a typed function handle followed by its arguments. A taskgroup joins its children on exit. await returns a value with the callback's checked schema, including records or tuples. Awaiting with options(timeout=seconds) limits the wait. A wait timeout does not cancel the task. cancel requests cancellation. taskinfo reports the state, completion sequence and failure diagnostics without consuming the result."},
        {"await_all|await_any|task_then", "Await several futures or submit a continuation.", R"HELP(function integer square_value(integer value){return value*value;}
future<integer> first=spawn(@square_value,2);
future<integer> second=task_then(first,@square_value);
[integer a,integer b]=await_all(first,second);
display(a,b);)HELP",
            "await_all returns an ordered tuple of results. await_any returns the one-based position of the first completed future, leaving the result available to await. task_then starts its callback after the predecessor succeeds. The callback accepts the predecessor result, or no argument when it returns void."},
        {"background|job", "Submit a task owned by the Studio session.", R"HELP(function integer square_value(integer value){return value*value;}
job<integer> calculation=background(@square_value,9);
display(taskinfo(calculation));
display(await(calculation));)HELP",
            "Use background with a typed function and its arguments. Inspect, cancel or await a live job in its originating session. Job handles are live resources and are excluded from ordinary data persistence."},
        {"mutex|shared|guard|with_lock|shared_get|shared_set", "Protect a typed shared value with a scoped guard.", R"HELP(function integer increment(guard lease,shared<integer> counter){
    integer next_value=shared_get(counter,lease)+1;
    shared_set(counter,lease,next_value);
    return next_value;
}
mutex gate=mutex();
shared<integer> counter=shared(gate,0);
display(with_lock(gate,@increment,counter));)HELP",
            "The scoped callback receives the guard as its first parameter. Read and write a shared value with the guard from its own mutex. Leave the scope before awaiting tasks or performing blocking channel operations. A guard belongs to its current task and scope."},
        {"condition|condition_wait|condition_notify", "Wait for changes protected by a specific mutex.",
            "function string wait_change(guard lease,condition changed){return condition_wait(changed,lease,options(timeout=2));}\nmutex gate=mutex();\ncondition changed=condition(gate);\ncondition_notify(changed,1);",
            "Test your shared predicate while holding the guard and recheck it after each wait. condition_wait temporarily releases the guard and reacquires it before returning. condition_notify(condition[,all]) notifies one or all waiters."},
        {"channel|send|receive|try_send|try_receive|close_channel|channel_info", "Pass typed values through a bounded FIFO channel.", R"HELP(channel<real> stream=channel(4,0.0,options(bytes=4096));
send(stream,2.5);
record message=receive(stream,options(timeout=1));
if(message.obtained){display(message.value);}
close_channel(stream);)HELP",
            "The prototype establishes the message type and schema. send and receive can suspend. The try operations return immediately. Check obtained before reading a received value. close_channel prohibits new sends and lets receivers drain existing messages. A channel wait cannot run while a mutex guard is held."},
        {"atomic|atomic_load|atomic_store|atomic_exchange|atomic_fetch_add|atomic_fetch_sub|atomic_compare_exchange", "Read or modify an atomic integer.", R"HELP(atomic counter=atomic(0);
integer previous=atomic_fetch_add(counter,1);
record changed=atomic_compare_exchange(counter,1,0);
display(previous,changed.exchanged);)HELP",
            "Use compare-exchange when an update depends on the previous value. Its result reports observed and exchanged. Exchange and fetch arithmetic return the previous value. Use a mutex with shared for consistency across several fields."},
        {"event|event_wait|event_set|event_reset|semaphore|with_permit", "Signal tasks or bound concurrent access to a resource.",
            "event ready=event();\nevent_set(ready);\ndisplay(event_wait(ready,options(timeout=2)));\nevent_reset(ready);\nsemaphore slots=semaphore(2);",
            "An event remains set until reset. A semaphore limits the number of active with_permit callbacks. The scoped callback releases its permit on exit. Waits use explicit timeout options where available."},
        {"team|team_run|barrier", "Run cooperating members with stable ranks.", R"HELP(team workers=team(2);
taskbatch<integer> ranks=team_run(workers,@(integer ordinal)=>ordinal);
display(parvalues(ranks));)HELP",
            "team_run passes the participant's one-based rank. Only active participants can call barrier for their team. Use barriers in team callbacks where every participating rank reaches the same phases. Independent parfor and parmap iterations use no team barriers."},
        // BEGIN ROADMAP EXTENSION HELP
        {"tensor|tensorvalues|tensorcoords|tensorinfo|nativetensors","Use complete fixed-shape native tensors of rank1..8.","tensor<2,3,4> T=tensor(0,[2,3,4]); tensor<H,2,2> Q=tensor(H.i,[2,2]);","Entries retain every real, complex, Pentarnion or immutable-algebra coefficient in column-major entry order. Runtime slices and copy-on-write assignments preserve shape/type/hash. Cached native callbacks support bounded scalar indexing and AD1/AD2/AD3, root/fit/optimization and ODE tensor states. Tensor products are explicitly entrywise; * does not imply contraction. Native input/output128 and ODE64 coordinate limits apply. See specs/typed_tensors_v0_2.txt and examples/linear-algebra-and-tensors/native-tensors."},
        {"jacobianpattern|jacobiansparse","Inspect conservative compiler Jacobian sparsity and evaluate native values.","record pattern=jacobianpattern(residual);record J=jacobiansparse(residual,point,options(parameters=options(...)));","The checked AST derives complete-coordinate one-based CSR without executing the callback. Patterns include branch/control dependencies and retain numeric zeros. jacobiansparse uses cached analytic AD values, without threshold guessing or a compressed-seed coloring claim. Matrices/tensors and immutable algebra hashes preserve their complete layout within128 input/output coordinates. See specs/structural_derivatives_and_dae_v0_2.txt."},
        {"daestructure|daeinitialize","Analyze conditional DAE structure and compute local complete consistent initials.","record structure=daestructure(residual,t,y,yp);record initial=daeinitialize(residual,t,y,yp,options(parameters=options(...)));","Compiler incidence, native matching and canonical offsets report a structural index candidate, not a general nonlinear index proof. A regular locally conditioned index0/1 partition uses compiled state/time derivatives and damped Newton to find consistent y, yp and acceleration. Higher-index/singular/piecewise initialization rejects. General nonlinear initial-parameter sensitivities are not claimed. lineardaesolve separately covers bounded constant pencils through index3. See specs/structural_derivatives_and_dae_v0_2.txt."},
        {"ito_transform","Transform exact drift, diffusion and covariance with the Itô chain rule.",R"HELP(syms x real;
record change=sympoly("ito_transform",0*x,x,options(diffusion=x,map=x^2));
mathdisplay(change.drift);)HELP","Supply exact polynomial coefficients over the rationals and a real state column. Independent standard Brownian channels are declared by the columns of the diffusion factor. The Jacobian maps diffusion and the Hessian supplies the Itô drift correction. Coefficients remain functions of the original states."},


        {"tetrahedralize_volume","Convert convex hexahedra, prisms or pyramids to conforming tetrahedra.",
            "record mesh=tetrahedralize_volume(vertices,cells);",
            "Supply straight, planar, strictly convex cells of one type. Shared faces use a common diagonal from the global vertex numbers. Pass mesh.vertices and mesh.tetrahedra to femsolve3 or femsolve3_certified. See docs/convex-volume-cell-conversion.md."},
        {"fdesolve|fderesume","Solve or continue common-order Caputo initial-value problems in binary64.",
            R"HELP(native function real relaxation(real t,real y){return -y;}
record first=fdesolve(@relaxation,1,options(alpha="1/2",t0=0,t1=1,steps=64,method="pi_trapezoid",checkpoint=1));
record next=fderesume(@relaxation,first.checkpoint,options(additional_steps=64));
plot(next.t,next.values);)HELP",
            "Use a checked native callback or typed ODE vector field with dimensionless time. Select pece for one correction or pi_trapezoid for a damped Newton solve with a native Jacobian. Use rhs_values for Caputo field samples. Optional output sampling and nested whole-history refinement leave the integration memory intact. Resume requires the matching field and original step and retains the full memory. See docs/fractional-product-integration.md and examples/delay-and-fractional-equations/fractional-relaxation."},
        {"fdemodel|caputodiff","Inspect common-order Caputo equations and manipulate a formal fractional derivative.",
            R"HELP(syms u t real;
record problem=fdemodel(-u,u,t,1,options(alpha="1/2",t0=0));
mathdisplay(problem);
mathdisplay(caputodiff(t^2,t,"1/2",0));)HELP",
            "The Caputo descriptor retains the order, lower terminal, initial conditions, and checked component RHS. A typed algebra model also retains the original bracketed equations. See docs/fractional-model-descriptors.md."},
        {"sdesolve_ito_system","Integrate coupled multivariate and algebra-valued Itô models on three grids.",
            R"HELP(record model=sdesolve_ito_system([0;0],[1,0;1,1],[0;0],
    options(duration=1,fine_steps=16,paths=256,seed=13,event_normals=[1,0],event_levels=1));
display(model.event_summary,model.bridge_summary);)HELP",
            "Use real constant coefficients or native drift and noise callbacks with time and state arguments. Algebra-valued callbacks retain their typed coefficient basis. Euler supports general diffusion fields. Milstein uses automatic derivatives for one driver or explicitly commuting noise fields. Refined samples retain paired errors and affine event evidence. See docs/multivariate-ito-refinement.md."},
        {"sdesolve_ito_refine","Compare Euler and Milstein on three coupled scalar stochastic grids.",
            R"HELP(record s=sdesolve_ito_refine([0,.15],[0,.45],1,
    options(duration=1,fine_steps=128,paths=512,seed=609,method="milstein"));
display(s.paired,s.strong_order);)HELP",
            "Drift and diffusion use ascending scalar polynomial coefficients. Coupled terminal RMS and mean differences share the finest Brownian increments. Replay with the seed and first_path. Use interpretation=\"stratonovich\" to add the scalar diffusion drift correction before integration. Constant and geometric coefficients have analytic references. See docs/coupled-ito-refinement.md."},
        {"sdesolve_geometric","Sample exact scalar multiplicative Itô transitions.",
         "record sim=sdesolve_geometric(.25,.3,2,options(duration=1.5,steps=8,paths=512,seed=2026));",
         "Samples dX=rate*X*dt+volatility*X*dW using its exact lognormal transition. Returns trajectory columns, terminal states and Brownian endpoints, and analytical and sample terminal moments. Signed nonzero states preserve their sign and zero is absorbing. Read sample_variance_available before using a one-path sample variance."},
        {"sde_passage","Estimate sampled SDE threshold-passage probability with a Wilson interval.",
         "record report=sde_passage(model.t,model.values,2,options(direction=\"above\",confidence=.95));",
         "Rows are common sample times and each column holds a path. Above and below are inclusive. First-hit indices are one-based and zero means right-censored at the final sample. Independent path columns are assumed. The interval describes hits on the supplied grid."},
        {"sdesolve_linear","Simulate a scalar affine Itô process with additive Gaussian diffusion.",
         "record sim=sdesolve_linear(-2,1,.75,3,options(duration=1,steps=64,paths=4096,seed=2026));",
         "Integrates dX=(rate*X+offset)dt+diffusion*dW with Euler-Maruyama. Requires a finite scalar initial state, positive duration, even steps and an explicit nonnegative seed. Terminal and coarse_terminal are independently seeded paths coupled by sums of two fine Brownian increments. The report distinguishes sampled moments, analytical population moments and Euler population moments. The coarse-fine RMS estimates the difference between coupled discretizations."},
        {"ddesolve","Integrate a nonlinear scalar delay equation using a cached native callback.",R"HELP(native function real feedback(real t,real current,real delayed){return delayed^2;}
record result=ddesolve(@feedback,[1;1],options(delay=1,steps=32,steps_per_delay=16));
display(result.values(end,1));)HELP","One finite positive delay. Declare the same real, complex, Pentarnion or algebra scalar for the present state, delayed state and return. Supply uniform coordinate rows or a native history function. The fixed-grid RK4 solver preserves typed multiplication brackets and returns real coordinate rows, breakpoint candidates, callback counts and cache provenance."},
        {"ddesolve_variable","Integrate a retarded DDE with a prescribed time-varying delay.",
            R"HELP(native function real feedback(real t,real now,real past){return past;}
record run=ddesolve_variable(@feedback,[1;1],options(delay_schedule=[0,1;.8,.8],step=.1));)HELP",
            "Use elapsed-time lag rows with strictly increasing delayed arguments. The numerical solver aligns steps to delay and propagated history knots. The maximum step cannot exceed the minimum lag."},
        {"ddesolve_state","Integrate a retarded DDE with one or more delays depending on time and the current state.",
            R"HELP(native function real feedback(real t,real now,real past){return past;}
native function real lag(real t,real now){return .75+.125*now/(1+now*now);}
record run=ddesolve_state(@feedback,@lag,[1;1],options(duration=2,step=.1,min_delay=.6875,max_delay=.8125));)HELP",
            "Supply a real-valued lag callback or a tuple of up to eight callbacks. The RHS takes time, the current state and one delayed state per lag in order. Use one lower and upper bound per lag. History covers the largest upper bound and the step respects the smallest lower bound. The accepted lags matrix has time rows and lag columns. Set align_events=1 to split at detected delayed-time crossings of history knots and propagated breakpoints. The events matrix reports event time, lag index and source time. Add event_search=\"stationary\" to probe retarded-time extrema with native derivatives and locate hidden pairs of crossings or numerical contact candidates. The matching event_evidence rows give code (0 sampled, 1 crossing bracket, 2 contact candidate), residual and bracket width. See docs/state-dependent-delay.md and examples/delay-and-fractional-equations/unbracketed-delay-events."},
        {"certify_retarded_delay","Certify retarded propagation with guarded elementary or piecewise continuous histories.",
R"HELP(syms x z t real;
record proof=sympoly("certify_retarded_delay",1+sin(z)^2,x,options(
    time=t,delayed=z,history=1,lag=rational("1/4"),
    history_lower=-1,upper=rational("1/2"),step=rational("1/32"),analytic=1));
display(proof.post_zero_slabs);)HELP",
            "Use exact rational or guarded elementary history, feedback and lags. Delayed derivatives are excluded from retarded equations. Set event_jet_order for exact point jets with factor-free grazing or degenerate crossing certificates. See docs/certified-retarded-and-neutral-delay.md."},

        {"certify_neutral_delay","Enclose a nonlinear neutral delay equation with exact interval bounds.",R"HELP(syms x z r t real;
record proof=sympoly("certify_neutral_delay",1+(r-1)^2/16,x,
    options(time=t,delayed=z,delayed_derivatives=r,history=1+t,lag=rational("1/4"),
        history_lower=rational("-1/4"),upper=rational("1/2"),step=rational("1/16")));
mathdisplay(proof.value);)HELP","Use exact rational polynomial numerators and optional explicit denominators. Supply history columns, exact history_knots and optional history denominators for piecewise data. The solver checks poles and C1 history compatibility and encloses the trajectory and its derivative over certified causal slabs. Set analytic=1 for exp, sin and cos expressions with exact startup identities and directed Arb enclosures. An optional events column checks transverse crossings and exclusions over certified slabs. Use event_grazing=1 to certify selected even-factor contacts, with optional exact event_invariants. The proof records the reached time and any unresolved event windows. See docs/certified-neutral-delay-bounds.md."},
        {"certified_history_delay_events","Certify state-dependent delay crossings using prescribed or verified computed history.",R"HELP(syms x z t real;
record r=sympoly("certified_history_delay_events",-z,x,options(time=t,delayed=z,history=1+t,
    lag=4/5+x/10,history_lower=-2,upper=rational("1/5"),sources=rational("-4/5")));
mathdisplay(r.value);)HELP","Exact rational polynomial right-hand sides, one lag and 1–3 states. The initial value is the history at zero. Validated flow and strict derivative tests certify transverse crossings and exclusions. Set propagate=1 to validate subsequent retarded steps using certified past slabs. A lag vector allows up to three lags and requires one full delayed-state symbol vector for each lag. Unproved slabs remain unresolved. Requires FLINT/Arb. See docs/certified-history-delay-events.md."},

        {"metric_geometry","Compute exact metric curvature, chart transitions and parallel transport.",
            R"HELP(syms x y t real;
symbolic_matrix g=[1,0;0,x^2];
record geometry=sympoly("metric_geometry",g,[x;y],options(path=[t;0],parameter=t));
mathdisplay(geometry.transport_generator);)HELP",
            "Use up to six rational coordinates. Supply path and parameter for a verified parallel transport equation, or chart and target for a two-way rational chart check. Triangular fractional-linear maps are inverted automatically. Supply inverse for other rational layouts. Apply vpa to the resulting symbolic entries with exact coordinate bindings. See docs/exact-metric-transport.md."},
        {"bayes_trajectory_design","Compare initial states, input protocols and observation schedules.",
            R"HELP(record chosen=bayes_trajectory_design(@transition,@observation,nominal,prior_covariance,
    (candidate_one,candidate_two),options(method="rk4"));
display(chosen.information_gain);)HELP",
            "Each candidate specifies initial, grid, inputs, schedule and noise. Native derivatives propagate parameter sensitivities for a discrete map or piecewise driven ODE. The score is local Gaussian information gain, using the specified noise covariance. See docs/trajectory-experiment-design.md."},
        {"geodesic_field","Derive an exact first-order geodesic field and verify metric-speed conservation.",
            R"HELP(syms r theta vr vt real;
symbolic_matrix g=[symexact("1"),symexact("0");symexact("0"),r^2];
record polar=sympoly("geodesic_field",g,[r;theta],options(velocities=[vr;vt]));
mathdisplay(polar.value);)HELP",
            "Use one to four coordinates and a symmetric exact rational metric with independent velocity symbols. Metric singularities and source guards stay attached. See docs/exact-geodesic-field.md."},
        {"exclude_periodic_orbits","Certify that a bounded box contains no nonconstant periodic orbit.",
            R"HELP(syms x y real;
record r=sympoly("exclude_periodic_orbits",[y;-x-y],[x;y],
    options(method="bendixson",lower=symexactmatrix("[-2;-2]"),upper=symexactmatrix("[2;2]")));)HELP",
            "Checks uniform strict drift of a weighted linear observable or, in two states, a strict sign of Dulac divergence. Incomplete or mixed-sign box covers leave orbit_excluded at zero. Requires FLINT/Arb. See docs/certified-box-periodic-exclusion.md."},
        {"discover_polynomial_connections","Discover polynomial-graph connections or planar Hamiltonian separatrices.",
            "record c=sympoly(\"discover_polynomial_connections\",F,X,options(kind=\"auto\",graph_degree=4));",
            "The exact search derives path geometry, endpoints and orientation from polynomial field coefficients. Each reported connection is defined over all real time."},
        {"certify_generalized_hopf","Certify a generalized Hopf point and switch to both cycle branches.",
            "record h=sympoly(\"certify_generalized_hopf\",F,X,options(parameters=[mu;nu]));",
            "A quintic radial restriction with independent linear and cubic coefficients yields exact generalized Hopf and cycle-fold data. A stable transverse block through dimension four is also supported."},
        {"certify_double_hopf","Certify an exact double-Hopf point and a mixed-mode invariant torus.",
            "record h=sympoly(\"certify_double_hopf\",F,X,options(parameters=[mu;nu]));",
            "Supply four real equations with two exact elliptic radial modes. The solver checks their irrational frequency ratio and gives exact torus parameters and normal stability."},
        {"certify_directional_escape","Certify finite or infinite physical escape time in a directional box.",
            "record e=sympoly(\"certify_directional_escape\",F,X,options(box=B,axis=1));",
            "Give one exact lower and upper endpoint per chart coordinate, starting with radial coordinate. Exact inward-face and radial inequalities certify the elapsed physical time."},
        {"verify_rational_connection","Verify an exact homoclinic or heteroclinic orbit over all real time.",
            R"HELP(syms x s real;
record front=sympoly("verify_rational_connection",x*(1-x),x,options(parameter=s,path=s));
mathdisplay(front.value);)HELP",
            "Supply an autonomous rational polynomial field and an exact rational path in s. The logistic map ds/dt=rate*s*(1-s) compactifies time. Studio proves absence of source poles on [0,1], the flow identity, and both endpoint equilibria. See docs/exact-connecting-orbits.md."},
        {"certify_affine_connection","Certify a heteroclinic orbit along the segment between two proposed equilibria.",
            R"HELP(syms x s real;
record front=sympoly("certify_affine_connection",x^2*(1-x)^3,x,options(start=0,finish=1,parameter=s));
mathdisplay(front.segment_speed);)HELP",
            "Studio derives the affine path and scalar speed, checks exact tangency and proves that the open segment contains no equilibrium. Endpoint orders prove that both equilibria are approached at infinite physical time. See docs/exact-connecting-orbits.md."},
        {"certify_planar_hopf","Certify the local crossing and cubic coefficient of a planar Hopf bifurcation.",
R"HELP(syms x y mu real;
record result=sympoly("certify_planar_hopf",[mu*x-y-(x^2+y^2)*x;x+mu*y-(x^2+y^2)*y],[x;y],
    options(parameter=mu,point=symexactmatrix("[0;0]"),parameter_value=0));)HELP","Supply a rational polynomial field and a rational equilibrium candidate. A certified report gives criticality, cycle stability and the parameter side of the local cycles."},
        {"certified_polynomial_delay_events","Verify a retarded or neutral polynomial DDE trajectory and certify events for up to three lags.",
            R"HELP(syms x z t real;
record cert=sympoly("certified_polynomial_delay_events",1+z-(1+t-1),x,
    options(time=t,delayed=z,history=1+t,continuation=1+t,lag=1,
        history_lower=-1,upper=2,sources=[0;1]));
mathdisplay(cert.value);)HELP",
            "Checks exact DDE identities on both used branches, the initial junction, and positive lag and history bounds. Reports all events of the derived polynomial lag by exact Sturm isolation. Supply one lag, 1 to 3 states and a known rational polynomial continuation. See docs/certified-polynomial-delay-events.md."},
        {"certified_delay_events","Certify all events for exact positive polynomial lags along a supplied trajectory.",
            R"HELP(syms t real;
record hits=sympoly("certified_delay_events",t+1+(t-1/4)^2,t,
    options(lower=0,upper=rational("1/2"),sources=-1));)HELP",
            "Exact Sturm counts include odd-multiplicity crossings, even-multiplicity contacts and interval endpoints. The value matrix contains lag, source, lower bound, upper bound, multiplicity, left sign, right sign and ordering group. Coincident and unresolved overlapping intervals share a group. Use exact rational endpoints and sources, and substitute a known exact trajectory into the lag first. See docs/certified-delay-events.md."},
        {"ddesolve_neutral_native","Integrate nonlinear neutral equations with sampled slope history and bounded positive lags.",
            R"HELP(native function real field(real t,real x,real past,real past_rate) {
    real difference=past_rate-1;
    return 1+.2*difference/(1+difference*difference);
}
record s=ddesolve_neutral_native(@field,.5,[.5;1],[1;1],options(duration=1,step=.125));)HELP",
            "Pass delayed states followed by their physical derivatives in lag order. Lags may be constants or bounded native callbacks. For a native history callback, pass \"automatic\" in place of derivative rows. The result records the maximum sampled delayed-derivative gain. See docs/nonlinear-neutral-delays.md."},
        {"ddesolve_neutral","Integrate a constant-coefficient neutral delay equation.",
            R"HELP(record run=ddesolve_neutral(.75,-.75,.25,[0;1],[1;1],options(delay=1,steps=64));)HELP",
            "Solves x'=A*x+B*x_delayed+C*x'_delayed with cubic Hermite histories, initial derivative compatibility and neutral coefficient infinity norm below one."},
        {"ddesolve_linear","Integrate a real linear system with one constant positive delay.","record trajectory=ddesolve_linear(0,1,[1;1],options(delay=1,steps_per_delay=64,steps=128));","One coordinate per history column. Uniform rows span t0-delay through t0. The solver aligns the fixed RK4 steps to the history knots, interpolates past states, and reports potential breakpoint times and the initial derivative jump."},
        {"daeanalyze|lineardaesolve","Analyze native residuals and solve bounded higher-index constant descriptor systems.","record info=daeanalyze(residual,time,y,yp);record simulation=lineardaesolve(E,A,forcing,y0,options(...));","Native residual/Jy/Jyp evidence distinguishes conditioned local index0/index1 under explicit fixed-rank assumptions. Constant regular real pencils through index3 use checked reduction, generated time jets and native IDAS; all original residuals remain checked. Consistent initialization and parameter probes retain hidden constraints. Pointwise ranks are not a global nonlinear index proof. See specs/higher_index_linear_dae_v0_2.txt."},
        {"pdeflux","Solve a periodic 1D or planar hyperbolic conservation law with a typed native flux.",R"(native function real flux(real t, real x, real n, real u) { return n*u; }
record result=pdeflux(flux,linspace(0,1,65),ones(1,64),options(times=[0,0.25],speed=1));)","The four-argument form uses one face vector. In the five-argument planar form pdeflux(flux,x_faces,y_faces,initial,settings), the native callback starts with real t,x,y,nx,ny and one typed cell state per result. Initial arrays have Ny rows and Nx columns. Each output sample occupies Ny consecutive rows, with the coordinates for each x cell in consecutive columns. Both forms use conservative Rusanov flux, forward Euler or limited second-order SSPRK2, and user-supplied characteristic-speed bounds. The planar CFL includes both spatial directions. See specs/pde_flux_v0_2.txt."},
        {"pdeimplicit|pdeimplicitcoeff|pdeimplicitslice|pdeconverge","Solve native implicit/adaptive full-coordinate PDEs.","record f=pdeimplicit(reaction,domain,initial,options(diffusion=.1,boundary=\"dirichlet\"));","FD1/FD2 and triangle P1 retain complete real/algebra coordinates, generated local Jacobians, ordered/spatiotemporal coefficients and explicit mixed boundary data. pdeconverge reports successive-grid numerical estimates, not rigorous bounds. See specs/implicit_pde_v0_2.txt."},
        {"femsystem|femsystemplot|femevaluate|femadapt|meshadapt|femtime|femtimecoeff|femtimeslice|femmixed|femmixedplot","Solve nonlinear, transient and mixed-order native H1 finite elements.","record f=femsystem(reaction,mesh,options(order=3,...));","Separate APIs provide uniform P1..P4 algebra/vector fields, native curved2..5D geometry, mixed/tagged Robin data, transient consistent-mass implicit integration, high-order reference sampling, conforming local adaptation, and real-R2 mixed H1 orders with native quasilinear flux Jacobians. Read each versioned layout; ragged mixed fields are not one shared nodal grid. See specs/fem_system_v0_2.txt, fem_time_v0_2.txt and fem_mixed_v0_2.txt."},
        {"petscsolve|petscroot","Use optional native PETSc sparse/nonlinear backends.","record r=petscsolve(A,b,options(method=\"gmres\"));","The lazy real PETSc module coordinates CPU grants and checks actual residuals. petscroot uses a cached compiled residual/Jacobian. Explicit unsupported/dependency errors replace silent solver substitution. See specs/petsc_v0_2.txt."},
        {"cadrectangle","Create a rectangular face in the XY plane.",
            R"HELP(record plate=cadrectangle(0,0,2,1); display(plate.area);)HELP",
            "cadrectangle(x,y,width,height) uses the lower-left corner and positive side lengths. The result is an OpenCASCADE shape. Use cadmesh to generate triangles or cadextrude to make a solid."},
        {"caddisk","Create a filled circle in the XY plane.",
            R"HELP(record disk=caddisk(1,0.5,0.2); display(disk.area);)HELP",
            "caddisk(x,y,radius) takes a centre and a positive radius. Subtract the disk from a larger face with caddifference to cut a hole."},
        {"cadellipse","Create a filled ellipse in the XY plane.",
            R"HELP(record oval=cadellipse(0,0,2,1); display(oval.area);)HELP",
            "cadellipse(x,y,rx,ry) takes a centre and two positive semi-axis lengths. Rotate the face around the z axis with cadrotate to change its orientation."},
        {"cadpolygon","Create a planar face from ordered XY vertices.",
            R"HELP(record ramp=cadpolygon([0,0;2,0;0,1]); display(ramp.area);)HELP",
            "Each row specifies one point along the boundary. Supply at least three distinct vertices in a simple loop. The final segment closes the profile."},
        {"cadbox","Create a rectangular solid aligned with the axes.",
            R"HELP(record block=cadbox(0,0,0,2,1,1); display(block.volume);)HELP",
            "cadbox(x,y,z,dx,dy,dz) takes a corner and three positive extents. Inspect bounds for the minimum and maximum coordinates. Use cadmesh to generate tetrahedra."},
        {"cadsphere","Create a spherical solid.",
            R"HELP(record ball=cadsphere(0,0,0,1); display(ball.area,ball.volume);)HELP",
            "cadsphere(x,y,z,radius) takes a centre and positive radius. For a triangular surface mesh use cadmesh(ball,h,options(mode=\"surface\"))."},
        {"cadcylinder","Create a solid cylinder along the z axis.",
            R"HELP(record rod=cadcylinder(0,0,0,0.2,2); display(rod.volume);)HELP",
            "cadcylinder(x,y,z,radius,height) uses the base centre and positive radius and height. Rotate the result to orient the cylinder in another direction."},
        {"cadcone","Create a cone or a truncated cone.",
            R"HELP(record taper=cadcone(0,0,0,1,0.5,2); display(taper.volume);)HELP",
            "cadcone(x,y,z,r1,r2,height) takes the base centre, radii at bottom and top, and a positive height along z. Use a zero top radius for a pointed cone."},
        {"cadtorus","Create a solid ring around the z axis.",
            R"HELP(record ring=cadtorus(0,0,0,2,0.5); display(ring.volume);)HELP",
            "cadtorus(x,y,z,major,minor) uses the ring centre. The major radius is the distance to the tube centreline. The positive tube radius must be smaller."},
        {"cadunion","Fuse regions or solids into a shape.",
            R"HELP(record joined=cadunion(caddisk(0,0,1),caddisk(1,0,1)); display(joined.area);)HELP",
            "Pass two shapes of the same dimension. Union counts the overlap once. To preserve internal interfaces between subdomains use cadfragment."},
        {"cadintersect","Keep the common area or volume of two shapes.",
            R"HELP(record overlap=cadintersect(cadrectangle(0,0,2,1),cadrectangle(1,0,2,1)); display(overlap.area);)HELP",
            "Use two coplanar faces or two solids. An empty or lower-dimensional contact cannot form a domain of the original dimension."},
        {"caddifference","Subtract one CAD shape from another.",
            R"HELP(record plate=caddifference(cadrectangle(0,0,2,1),caddisk(1,0.5,0.2)); display(plate.area);)HELP",
            "caddifference(base,tool) retains the part of base outside tool. In 3D extend the cutter beyond both ends of a through-hole to avoid coincident end faces."},
        {"cadfragment","Partition a model into regions with shared interfaces.",
            R"HELP(record split=cadfragment(cadbox(0,0,0,2,1,1),cadbox(1,0,0,2,1,1)); display(split.solids);)HELP",
            "Split the two shapes along their intersections, preserving regions for a conforming mesh. Inspect regions and interfaces in the cadmesh result before mapping group IDs."},
        {"cadtranslate","Move a CAD shape by a displacement vector.",
            R"HELP(record raised=cadtranslate(caddisk(0,0,1),0,0,2); display(raised.bounds);)HELP",
            "cadtranslate(shape,dx,dy,dz) adds signed offsets. Keep a reference to the original shape to build multiple instances or loft between sections."},
        {"cadrotate","Rotate a CAD shape around an oriented axis.",
            R"HELP(record arm=cadrotate(cadbox(0,0,0,2,1,1),0,0,0,0,0,1,acos(-1)/2); display(arm.bounds);)HELP",
            "cadrotate(shape,ox,oy,oz,ax,ay,az,angle) takes a point on the axis, a nonzero direction and an angle in radians."},
        {"cadscale","Scale a shape uniformly about the origin.",
            R"HELP(record scaled=cadscale(cadbox(0,0,0,1,1,1),2); display(scaled.volume);)HELP",
            "Use a positive factor. Length, area and volume scale by the first, second and third powers of the factor respectively. Translate first to centre the scaling at another point, then translate back."},
        {"cadmirror","Reflect a CAD shape in a plane.",
            R"HELP(record reflected=cadmirror(cadbox(1,0,0,1,1,1),0,0,0,1,0,0); display(reflected.bounds);)HELP",
            "cadmirror(shape,ox,oy,oz,nx,ny,nz) uses a point in the plane and a nonzero normal. The example reflects in the YZ plane."},
        {"cadextrude","Extrude a face into a solid.",
            R"HELP(record slab=cadextrude(cadrectangle(0,0,2,1),0,0,0.5); display(slab.volume);)HELP",
            "cadextrude(profile,dx,dy,dz) sweeps a face along a displacement vector. A vector lying in the plane of the face cannot create volume. Cut holes before extrusion to carry them through the solid."},
        {"cadrevolve","Revolve a planar profile around an axis.",
            R"HELP(record sleeve=cadrevolve(cadrectangle(1,0,1,1),0,0,0,0,1,0,acos(-1)); display(sleeve.volume);)HELP",
            "cadrevolve(profile,ox,oy,oz,ax,ay,az,angle) uses a point, an axis direction and a sweep in radians. Keep the profile to one side of the axis to avoid overlap."},
        {"cadloft","Join two section profiles into a solid.",
            R"HELP(record taper=cadloft(caddisk(0,0,1),cadtranslate(caddisk(0,0,0.5),0,0,2)); display(taper.volume);)HELP",
            "Supply two separated simple sections. Start with parallel profiles and check the resulting volume. Use cadextrude when both sections are identical and differ only by translation."},
        {"cadsweep","Sweep a face along a path in space.",
            R"HELP(record rod=cadsweep(caddisk(0,0,0.2),[0,0,0;0,0,2]); display(rod.volume);)HELP",
            "Pass the profile and a matrix of XYZ path points in traversal order. Place the section at the start, perpendicular to the first segment. Avoid repeated points and self-intersections."},
        {"cadsew","Sew imported faces into a closed solid.",
            R"HELP(record shell=cadread("part.igs"); record solid=cadsew(shell,1e-6); display(solid.volume);)HELP",
            "cadsew(shape,tolerance) joins edges within a positive tolerance. Use it for a collection of faces that encloses a volume. Compare the recovered solid count, dimensions and volume against the design before meshing."},
        {"cadread","Read a STEP, IGES or BREP model.",
            R"HELP(if (!fs.exists("sample.brep")) { cadwrite(cadbox(0,0,0,1,1,1),"sample.brep"); }
record part=cadread("sample.brep"); display(part.bounds);)HELP",
            "Use a .step, .stp, .iges, .igs or .brep file. Verify bounds and solid count after import. A set of faces alone does not enclose a meshable volume."},
        {"cadwrite","Save a CAD shape for interchange.",
            R"HELP(if (!fs.exists("sample.step")) { cadwrite(cadbox(0,0,0,1,1,1),"sample.step"); })HELP",
            "Use cadwrite(shape,path) with .step, .stp, .iges, .igs or .brep. Choose a fresh path. To save mesh cells instead, use cadmeshwrite."},
        {"cadmesh","Generate triangles or tetrahedra from CAD geometry.",
            R"HELP(record grid=cadmesh(cadbox(0,0,0,1,1,1),0.3); display(grid.cell_count,grid.min_quality);)HELP",
            "cadmesh(shape,h[,options(...)]) asks Gmsh for target element size h. The default generates XY triangles for planar domains and tetrahedra for solids. Select mode=\"planar\", \"volume\" or \"surface\" explicitly for planar, volumetric or embedded triangular meshes respectively. Choose geometry_order=2 for curved edges on the CAD boundary. Reduce h if the geometry folds. Use refine_box=[xmin,ymin,zmin,xmax,ymax,zmax,local_h] for local sizing. boundary_map and region_map take [old,new] rows. The result contains vertices, one-based cells, boundary, regions, interfaces, quality and measure."},
        {"cadplot","Display a CAD shape or generated mesh in a Studio figure.",
            R"HELP(record grid=cadmesh(caddisk(0,0,1),0.15); cadplot(grid);)HELP",
            "Use cadplot(mesh) to inspect an existing discretisation or cadplot(shape,h) to choose a display mesh size. Displaying a tetrahedral volume shows its exterior."},
        {"cadmeshwrite","Save a generated mesh as a VTK file.",
            R"HELP(if (!fs.exists("sample.vtk")) { cadmeshwrite(cadmesh(caddisk(0,0,1),0.2),"sample.vtk"); })HELP",
            "cadmeshwrite(mesh,path) accepts a cadmesh result. Use a fresh .vtk filename for a legacy unstructured grid and keep the CAD shape separately for remeshing."},
        {"cadgroups","Inspect the position and size of each mesh group.",
            R"HELP(record part=cadmesh(cadbox(0,0,0,1,1,1),0.25); display(cadgroups(part,"boundary"));)HELP",
            "Choose \"boundary\", \"region\" or \"interface\". Each row gives [group,element_count,xmin,ymin,zmin,xmax,ymax,zmax]. For a planar mesh z is zero. Inspect these bounds before remapping tags with cadmesh."},
        {"cadfillet","Round the edges of a solid.",
            R"HELP(record rounded=cadfillet(cadbox(0,0,0,2,1,1),0.1); display(rounded.volume);)HELP",
            "cadfillet(solid,radius) rounds eligible edges. Use a positive radius smaller than the spacing between adjacent features. Reduce it if the new faces overlap."},
        {"cadchamfer","Bevel the edges of a solid.",
            R"HELP(record bevelled=cadchamfer(cadbox(0,0,0,2,1,1),0.1); display(bevelled.volume);)HELP",
            "cadchamfer(solid,distance) applies a straight bevel to eligible edges. Use a positive distance small enough to preserve neighbouring features. For a rounded edge use cadfillet."},
        {"mpmodel","Create a named model in Multiphysics Modelling.",
            R"HELP(record m=mpmodel("Plate");)HELP",
            "Create a model record, add a mesh with mpcomponent and retain the updated model returned by each definition. A stationary or transient study selects one component and one or more fields. See docs/multiphysics-modelling.md."},
        {"mpcomponent","Add a named planar or volume mesh to a model.",
            R"HELP(record slab=cadfragment(cadrectangle(0,0,2,1),cadrectangle(0,0,1,1));
record grid=cadmesh(slab,0.25);
m=mpcomponent(m,"part",grid,
    options(length_unit="mm",thickness=1,thickness_unit="mm"));)HELP",
            "Pass a cadmesh record with XY triangles or volume tetrahedra. Lengths default to metres. For a planar mesh, thickness defaults to 1 m. Subsequent selections, materials, fields and conditions belong to the latest component. See docs/multiphysics-modelling.md."},
        {"mpselect","Name cells, exterior boundaries, interfaces, vertices or edges.",
            R"HELP(m=mpselect(m,"bulk","region");
m=mpselect(m,"hot","boundary",options(box=[0,0,0,0,1,0]));
m=mpselect(m,"cold","boundary",options(box=[2,0,0,2,1,0]));
m=mpselect(m,"joint","interface");)HELP",
            "Choose region, boundary, interface, vertex or edge. Omit options for all entities of that kind. Supply tags or a closed box [xmin,ymin,zmin,xmax,ymax,zmax] in mesh units. Every vertex must lie in the box. If both filters are given, both must match. See docs/multiphysics-modelling.md."},
        {"mpindices","Inspect the one-based indices in a named selection.",
            R"HELP(matrix ids=mpindices(m,"hot"); display(ids);)HELP",
            "Use a selection from the latest component. Region, boundary and interface indices identify rows in the mesh tables. Vertex indices refer to mesh points. Edge indices refer to unique sorted vertex pairs in lexicographic order. See docs/multiphysics-modelling.md."},
        {"mpmaterial","Assign a material and its properties to a region.",
            R"HELP(m=mpmaterial(m,"film","bulk");)HELP",
            "Cover each cell exactly once. For a fluid use density in kg/m^3 and dynamic_viscosity in Pa s. See examples/multiphysics/fluid-flow/couette-flow. For isotropic solids supply young_modulus and poisson_ratio or bulk_modulus and shear_modulus in SI. Add quantities with mpproperty or pass options(conductivity=2,conductivity_unit=\"W/(m*K)\") for a single heat study. Give source and source_unit for volumetric generation. A diffusion expression in mpequation can supply the transport coefficient. See docs/multiphysics-modelling.md."},
        {"mpproperty","Add a material quantity or a field-dependent law.",
            R"HELP(m=mpproperty(m,"film","thermal_conductivity",2,"W/(m*K)");
m=mpproperty(m,"film","electrical_conductivity","10/(1+0.002*(T-300))","S/m");)HELP",
            "Supply numeric data and its unit, or a conductivity or source expression evaluated in SI. A native real function with named real parameters and one scalar return can also supply a law. The active study prefers thermal_conductivity or electrical_conductivity to conductivity and heat_source or current_source to source. This law makes electrical conductivity depend on temperature. For a transient volume field u, use u_capacity for material-specific storage. See docs/multiphysics-modelling.md."},
        {"mpphysics","Declare a physics interface with a field name and optional settings.",
            R"HELP(record plate_model=mpmodel("Conducting plate");
plate_model=mpcomponent(plate_model,"part",cadmesh(cadrectangle(0,0,1,1),0.25));
plate_model=mpselect(plate_model,"solid","region");
plate_model=mpmaterial(plate_model,"alloy","solid");
plate_model=mpphysics(plate_model,"heat_transfer","T",
    options(selection="solid",conductivity=2,initial=300));)HELP",
            "Use mpphysics(model,kind,name[,options]). For fluids declare creeping_flow or laminar_flow before heat, species or algebra_transport. Other interfaces include solid_mechanics, heat_transfer, electric_currents, electrostatics, transport_diluted_species, chemical_reaction, membrane_transport, general_form_pde or coefficient_form_pde. Assign a material to each cell. Give coefficients in SI. Use the new field name in mpboundary, mpcouple, mpstudy and mpresult. A domain study solves all selected fields together. See docs/multiphysics-modelling.md."},
        {"mpreaction","Apply one rate to several species with signed stoichiometric coefficients.",
            R"HELP(record vessel=mpmodel("Closed chamber");
vessel=mpcomponent(vessel,"part",cadmesh(cadrectangle(0,0,1,1),0.25));
vessel=mpselect(vessel,"fluid","region");
vessel=mpmaterial(vessel,"mixture","fluid");
vessel=mpphysics(vessel,"chemical_reaction","A",options(initial=1));
vessel=mpphysics(vessel,"chemical_reaction","B",options(initial=0));
vessel=mpreaction(vessel,"A,B",[-1,1],"0.4*A","mol/(m^3*s)");
record mixture=mpsolve(mpstudy(vessel,"A,B",options(type="transient",end_time=1,step=0.05)));
display(mpintegrate(mixture)+mpintegrate(mpresult(mixture,"B")));)HELP",
            "Use mpreaction(model,fields,coefficients,rate,unit). Match one coefficient to each field in the comma-separated list. Negative coefficients consume species and positive ones produce them. Give the fields the same spatial support. A rate can depend on a temperature field included in the same study. This one-to-one reaction preserves the sum of amounts in a sealed vessel. See examples/multiphysics/transport/reactive-chamber."},
        {"mpfield","Declare a temperature, electrical potential or equation field.",
            R"HELP(m=mpfield(m,"V","electric");
m=mpfield(m,"T","heat",options(initial=300));)HELP",
            "Choose heat (K), electric (V) or equation with unit and source_unit. The default is a real region field. Use named real scalar fields for coupling. Linear conduction also accepts complex, vector, tensor and algebra coordinates with a declared width and, for algebra fields, an identity. For transient heat or equation fields, supply capacity and capacity_unit or a volume material capacity. Set initial to a number or an expression in position and t. Electric potential defaults to zero capacity. Use selection to restrict a field to a region. In a domain study count each coordinate toward the limit of 16. For algebra fields write the equations in the chosen basis, with q_1, q_2 and so on for a field named q. Set location=\"boundary\" for an exterior surface or location=\"interface\" for an internal one. Name the matching selection. See docs/multiphysics-modelling.md."},
        {"mpboundary","Apply a condition on a named exterior boundary.",
            R"HELP(m=mpboundary(m,"V","hot","fixed",options(value=2,unit="V"));
m=mpboundary(m,"V","cold","fixed",options(value=0,unit="V"));
m=mpboundary(m,"T","hot","fixed",options(value=300,unit="K"));
m=mpboundary(m,"T","cold","fixed",options(value=300,unit="K"));)HELP",
            "The default fluid wall is no_slip. Use velocity, flow_rate, pressure, normal_pressure, slip, traction or periodic to drive flow or change the wall. Velocity, pressure and traction loads accept switch_times and factors in transient studies. Use fixed, roller, displacement, traction or inward pressure for solids. Give nonzero displacements in length units and distributed loads in pressure units. Choose fixed, flux, insulated, robin or periodic for standard studies. For a dynamic fixed value, use a domain study with an expression such as options(value=\"300+5*t\",unit=\"K\"). Flux and Robin loads can also depend on local fields. Positive flux enters the component in W/m^2 or A/m^2. Robin uses an ambient value and a coefficient with coefficient_unit. Periodic uses paired to name the matching boundary. Faces with no applied condition or exchange have zero normal flux. In stationary conduction anchor each connected domain with a fixed value or positive Robin conductance. See docs/multiphysics-modelling.md."},
        {"mpinterface","Set continuity or finite contact between two regions.",
            R"HELP(m=mpinterface(m,"T","joint","continuity");)HELP",
            "Use an interface selection on a conforming mesh. Continuity is the default. For two different restricted fields use mptransfer. For contact use options(coefficient=4000,coefficient_unit=\"W/(m^2*K)\") for heat, or a conductance in S/m^2 for electricity. Zero conductance insulates the interface. See examples/multiphysics/heat-transfer/thermal-contact and docs/multiphysics-modelling.md."},
        {"mpequation","Define a bulk or surface field equation using SI expressions.",
            R"HELP(m=mpequation(m,"T",options(source="1000*(300-T)",material="film"));)HELP",
            "For a real field, diffusion and source replace their material values. The terms flux_x, flux_y and in 3D flux_z add to the physical flux. Omit material to apply the law throughout the field support. In a domain study use SI constants or mpparameter for model parameters. Use coordinates in metres, field names, gradients such as T_x, arithmetic, powers or functions such as exp and log. A native scalar function binds its real parameters by name. Use t in seconds for transient laws. On a boundary or internal membrane, a constant diffusion term acts tangentially and defaults to zero. Expressions use numerical SI values without dimensional inference. See examples/multiphysics/transport/nonlinear-diffusion and docs/multiphysics-modelling.md."},
        {"mpcouple","Transfer spatial Joule heating or check temperature feedback.",
            R"HELP(m=mpcouple(m,"joule_heating","V","T");)HELP",
            "Add minus the dot product of current density and the potential gradient to the heat source. For two electric fields joined by mptransfer, couple both to the heat field to include dissipation at the contact. The shared-field method with mpinterface computes volume losses only. A conductivity expression referencing T creates feedback automatically. The optional temperature_feedback relation from T to V checks this dependency. See examples/multiphysics/electricity/nonuniform-joule and docs/multiphysics-modelling.md."},
        {"mpexchange","Transfer material between a volume field and a boundary field.",
            R"HELP(record layer=mpmodel("Membrane");
layer=mpcomponent(layer,"part",cadmesh(cadrectangle(0,0,1,1),0.2));
layer=mpselect(layer,"bulk","region");
layer=mpselect(layer,"wall","boundary");
layer=mpmaterial(layer,"medium","bulk");
layer=mpfield(layer,"u","equation",options(unit="mol/m^3",source_unit="mol/(m^3*s)",
    initial=1,capacity=1,capacity_unit="1"));
layer=mpequation(layer,"u",options(diffusion="0.1"));
layer=mpfield(layer,"s","equation",options(location="boundary",selection="wall",
    unit="mol/m^2",source_unit="mol/(m^2*s)",initial=0,capacity=1,capacity_unit="1"));
layer=mpexchange(layer,"u","s","0.4*u-0.1*s","mol/(m^2*s)");
record run_layer=mpstudy(layer,"u,s",options(type="transient",end_time=1,step=0.1));
record layer_result=mpsolve(run_layer);
mpplot(layer_result,options(field="s",frame=2));)HELP",
            "Supply the model, bulk field, surface field, rate expression or native scalar function, and rate unit per area per second. Positive flux leaves the bulk and enters the surface at equal rates. Give each surface at most one exchange law. Check the stored and exchange histories with mpresult. See examples/multiphysics/transport/membrane-exchange and docs/multiphysics-modelling.md."},
        {"mpstudy","Select one field or a comma-separated field list for a stationary or transient study.",
            R"HELP(record study=mpstudy(m,"V,T",options(component="part",
    coupling="fully_coupled",jacobian="automatic",tolerance=1e-9,
    absolute_tolerance=1e-12,max_iterations=40,relaxation=1));)HELP",
            "Flow uses quadratic velocity and linear pressure. For transient flow use type=\"transient\", times=[0,0.1,0.2], step=0.01 and scheme=\"bdf2\" or \"be\". See mpflowrate. Solids default to quadratic displacement. Use load_steps for incremental equilibrium and solver to select auto, direct, minres or gmres. For scalar fields choose order=2 for quadratic elements or orders=[2,1] for two fields of different degrees. Quadrature is automatic unless you specify a degree from 4 to 12. For transient studies adapt_times=[0.25,0.5] requests local refinement at two interior times in seconds. Stationary studies support one_way in forward order, segregated updates or a fully_coupled solve. For restricted fields, use options(type=\"domains\") in a stationary study or add domains=1 to transient options. These studies require fully_coupled. For time integration use options(type=\"transient\",end_time=1,step=0.05,method=\"bdf2\",save_every=2). Use seconds. Start time defaults to zero. For scalar fields the uniform step never exceeds step. Backward Euler is the default and starts BDF2. For adaptive domain studies use method=\"bdf\" with end_time, rtol, scalar or per-coordinate atol and increasing output_times. Omit step and save_every. Set max_iterations and max_ic_iterations to limit the Newton iterations in a step and at initialisation. Use initial_solution for a compatible stationary solution. Transient domain studies require fully_coupled Newton solves. List volume fields before surface fields. Recreate the study after editing the model. See examples/multiphysics/electricity/electrothermal-feedback and docs/multiphysics-modelling.md."},
        {"mpconvergence","Compare solutions on successive meshes and polynomial spaces.",
            R"HELP(record sample=mpcomponent(mpmodel("Mesh check"),"sheet",cadmesh(cadrectangle(0,0,1,1),0.35));
sample=mpselect(sample,"solid","region");
sample=mpselect(sample,"rim","boundary");
sample=mpmaterial(sample,"plate","solid");
sample=mpphysics(sample,"heat_transfer","Temp",options(conductivity=1,source=12));
sample=mpboundary(sample,"Temp","rim","fixed",options(value=300,unit="K"));
record thermal_study=mpstudy(sample,"Temp",options(order=2));
record report=mpconvergence(thermal_study,options(levels=3,field="Temp",quantity="maximum"));
display(report.spatial_status,report.spatial_history);
mpplot(report,options(quantity="convergence"));)HELP",
            "Set refinement to uniform, adaptive or hp. With hp, inspect hp_history for linear and quadratic counts, cell subdivisions and promotions. For a stationary mean or integral, indicator=\"goal\" uses an enriched adjoint to estimate the signed correction. Levels include the original grid. Compare changes in the monitored quantity and field values. Inspect spatial_status before accepting a result. The indicator plot highlights regions for refinement. It gives no certified error bound. See examples/multiphysics/mesh-refinement/l-shaped-domain."},
        {"mpsolve","Solve a stationary or transient model.",
            R"HELP(record sol=mpsolve(study);
display(sol.converged,sol.iterations,sol.residual,sol.balance);)HELP",
            "The first field supplies the default values, flux and reactions. On higher-order meshes points and values include edge nodes. Cells identify corners. Inspect field_orders, element_orders, dofs and geometry_order. The matrix adapt_history reports each mesh change and the old and new cell and DOF counts. For local mesh refinement use mpsolve(study,options(spatial_adaptive=true,max_refinements=2,spatial_rtol=0.001)). See mpconvergence. Inspect history and backtracks for nonlinear iterations. For transient studies, steps counts time steps, times lists saved times and values describes the final state. Compare the signed supply balance with the incoming power or current. For finite contact, keep both values at a shared position. See examples/multiphysics/heat-transfer/multilayer-slab and docs/multiphysics-modelling.md."},
        {"mpresult","Read a named field from an existing study result.",
            R"HELP(record temp=mpresult(sol,"T");
display(temp.integral,temp.balance);)HELP",
            "Use the field name from mpstudy. Read points in metres, one-based cells, nodal values, cell flux and reactions. The sources column holds cell averages. The integral gives the integrated cell source. In a domain heat result inspect joule_bulk, joule_contact and joule_power for the final volume, interface and combined electrical losses in watts. Transient samples group columns by saved frame. Read stored, exchange and balance_history by saved time and field coordinate. Exchange is positive inward. See examples/multiphysics/transport/coupled-reaction-diffusion and docs/multiphysics-modelling.md."},
        {"mpplot","Plot a solved field in the current figure.",
            R"HELP(mpplot(sol,options(field="T"));)HELP",
            "Use mpplot(solution) for the first field, or choose a field by name. For a solid choose quantity=\"von_mises\", deformation_scale=1 and show_original=true. Use vectors=\"displacement\" or \"principal_stress_1\" to overlay arrows. The optional coordinate index starts at one. For fluid frames use mpplot(mpframe(running,2),options(quantity=\"speed\")) or select pressure or vorticity. Use seeds for streamlines. For other saved transient frames use mpplot(sol,options(field=\"s\",frame=2)). Frames start at one, include the initial and final states and default to the final state. Check sol.times for their times. Plot spatial studies with quantity=\"convergence\" for the monitored value against element count or \"spatial_error\" for the nodal indicator map. For adaptive diagnostics select quantity=\"timestep\", \"order\", \"error\" or \"iterations\". See examples/multiphysics/electricity/conducting-block and docs/multiphysics-modelling.md."},
        {"mpparameter","Declare a named scalar constant for domain equations and boundary laws.",
            R"HELP(m=mpparameter(m,"ramp",5,"K/s");)HELP",
            "Give the model, name, number and physical unit. The domain solver converts the parameter to SI before evaluating expressions such as 300+ramp*t. Choose names distinct from fields and coordinate symbols. Formula arithmetic uses the numerical SI values. See docs/multiphysics-modelling.md."},
        {"mptransfer","Transfer a conserved quantity across a selected interface.",
            R"HELP(record joint_grid=cadmesh(cadfragment(cadrectangle(0,0,2,1),
    cadrectangle(0,0,1,1)),0.25);
record contact_model=mpmodel("Two layers");
contact_model=mpcomponent(contact_model,"part",joint_grid);
contact_model=mpselect(contact_model,"left","region",options(box=[0,0,0,1,1,0]));
contact_model=mpselect(contact_model,"right","region",options(box=[1,0,0,2,1,0]));
contact_model=mpselect(contact_model,"joint","interface");
contact_model=mpselect(contact_model,"hot","boundary",options(box=[0,0,0,0,1,0]));
contact_model=mpselect(contact_model,"cold","boundary",options(box=[2,0,0,2,1,0]));
contact_model=mpmaterial(contact_model,"first","left",options(conductivity=2,conductivity_unit="W/(m*K)"));
contact_model=mpmaterial(contact_model,"second","right",options(conductivity=2,conductivity_unit="W/(m*K)"));
contact_model=mpfield(contact_model,"Ta","heat",options(selection="left",initial=320));
contact_model=mpfield(contact_model,"Tb","heat",options(selection="right",initial=300));
contact_model=mpboundary(contact_model,"Ta","hot","fixed",options(value=330,unit="K"));
contact_model=mpboundary(contact_model,"Tb","cold","fixed",options(value=290,unit="K"));
contact_model=mpparameter(contact_model,"hjoint",1,"W/(m^2*K)");
contact_model=mptransfer(contact_model,"joint","Ta","Tb","hjoint*(Ta-Tb)","W/m^2");
record a=mpsolve(mpstudy(contact_model,"Ta,Tb",options(type="domains")));
record b=mpresult(a,"Tb");
display("Outward heat rates",mpflux(a,"joint"),mpflux(b,"joint"));
display("Temperature difference",mpjump(a,"Ta","Tb","joint"));
assert(abs(mpflux(a,"joint")-20)<1e-6 && abs(mpflux(b,"joint")+20)<1e-6);)HELP",
            "Pass the model, selection, donor, receiver, rate law and rate unit. The solver subtracts a positive rate from the donor and adds it to the receiver. The two traces can differ. For matching multi-coordinate fields append options(coordinate=1) to select the first basis coordinate. Define a separate transfer for each coordinate that crosses the interface. For storage on an internal membrane, define an interface field and use separate incoming and outgoing laws. See examples/multiphysics/transport/two-compartment-diffusion."},
        {"mpkinetics","Declare a local differential equation or an algebraic constraint.",
            R"HELP(record local_grid=cadmesh(cadrectangle(0,0,1,1),0.25);
record local_model=mpmodel("Local kinetics");
local_model=mpcomponent(local_model,"part",local_grid);
local_model=mpselect(local_model,"body","region");
local_model=mpmaterial(local_model,"sample","body");
local_model=mpfield(local_model,"g","equation",options(selection="body",unit="1",source_unit="1/s",
    initial=0,capacity=1,capacity_unit="1"));
local_model=mpfield(local_model,"a","equation",options(selection="body",unit="1",source_unit="1",initial=0));
local_model=mpkinetics(local_model,"g","0.3*(1-g)-0.2*g");
local_model=mpkinetics(local_model,"a","a-g*g",options(algebraic=1));
record r=mpsolve(mpstudy(local_model,"g,a",options(type="transient",end_time=1,step=0.05)));
record aux=mpresult(r,"a");
matrix defect=max(abs(aux.values-r.values.*r.values));
display("Gate and its square",mpaverage(r),mpaverage(aux));
assert(defect(1)<1e-7);)HELP",
            "The local ODE uses the field capacity times its time derivative on the left and the rate expression on the right. With options(algebraic=1) the expression is a residual set to zero. Use zero or omitted capacity for that field, a consistent initial state and a nonsingular constraint. Include each dependent field in the study. See docs/multiphysics-modelling.md."},
        {"mpintegrate","Integrate a scalar field over its geometric support.",
            R"HELP(real total=mpintegrate(a);
real start_value=mpintegrate(r,options(frame=1));)HELP",
            "Use a domain solution or a field obtained with mpresult. Integrate the nodal field with element weights, including thickness on planar models. The result differs from the total source and, for nonunit capacity, from stored. Omit frame for the last state."},
        {"mpaverage","Calculate the spatial mean of a scalar field.",
            R"HELP(real mean_temp=mpaverage(b);)HELP",
            "Divide the field integral by its support measure. The answer keeps the field unit. Use options(frame=1) for the first saved state of a domain study. A mean of mesh vertices alone would overrepresent refined regions."},
        {"mpflux","Integrate the final outward flux through a named selection.",
            R"HELP(real outgoing=mpflux(a,"joint");)HELP",
            "Use a domain result for one volume field and a boundary or interface that bounds it. A positive result leaves this region. Higher-order studies integrate the outward constitutive trace at face quadrature points. The original linear path uses the recovered cell flux. For a conservation check also inspect balance and exchange, since flux recovered from point gradients can differ from the applied interface law."},
        {"mptrace","Read a field on one side of a selected joint or boundary.",
            R"HELP(matrix left_values=mptrace(a,"joint");)HELP",
            "Pass a scalar volume result from a domain study and the selection name. The column contains values at selected nodes from that side. Use mpresult to select the opposite field or mpjump to compare them. Append options(frame=1) for the first saved state."},
        {"mpjump","Subtract the second trace from the first on a shared joint.",
            R"HELP(matrix delta=mpjump(a,"Ta","Tb","joint");)HELP",
            "Supply the domain study result, two volume field names and an interface name. The column gives first minus second in matching node order. Swapping the fields reverses the sign. Use options(frame=1) to choose the initial state."},
        {"mpprobe","Sample a field at one or more fixed positions through saved times.",
            R"HELP(matrix history=mpprobe(a,[0.5,0.5]);)HELP",
            "Pass a domain result and a matrix of points inside the field support. Put one position per row in metres, with two columns in the XY plane or three in space. Scalar results have one column per point and one row per saved time. For flow use options(quantity=\"pressure\") for pressure or omit options for the velocity vector. Solid results have one row per point and one column per displacement component. Both use the solution basis."},
        {"mpenergy","Define a finite-strain energy per reference volume for a solid.",
            R"HELP(record rod_model=mpcomponent(mpmodel("Expansion"),"rod",cadmesh(cadbox(0,0,0,1,1,1),0.5));
rod_model=mpselect(rod_model,"body","region");
rod_model=mpselect(rod_model,"anchor","boundary",options(box=[0,0,0,0,1,1]));
rod_model=mpmaterial(rod_model,"polymer","body",options(bulk_modulus=2e6,shear_modulus=5e5));
rod_model=mpphysics(rod_model,"solid_mechanics","u");
rod_model=mpboundary(rod_model,"u","anchor","fixed");
rod_model=mpenergy(rod_model,"u","mu/2*(I1bar-3)+K/2*(J-1)^2");)HELP",
            "Pass a scalar energy formula in Pa. Use I1, I2, I1bar, I2bar, J, mu, K and lambda. Studio differentiates the energy twice for stress and Newton updates. Check the stress-free state and choose small enough load increments to keep positive Jacobians. See examples/multiphysics/solid-mechanics/hyperelastic-compression."},
        {"mpcoupling","Connect fields for heat, species, flow or solid mechanics.",
            R"HELP(rod_model=mpphysics(rod_model,"heat_transfer","T",options(conductivity=1,initial=300));
rod_model=mpboundary(rod_model,"T","anchor","fixed",options(value=310,unit="K"));
rod_model=mpcoupling(rod_model,"thermal_expansion","T","u",options(alpha=1e-5,reference_temperature=300));
record expanded=mpsolve(mpstudy(rod_model,"T,u",options(order=2,load_steps=2)));)HELP",
            "Fluid couplings include fluid_transport, buoyancy, electric_force and fluid_load. See examples/multiphysics/fluid-flow/natural-convection-cavity. For thermal expansion use alpha in inverse kelvin and reference_temperature in K. Chemical swelling uses chemical_swelling, beta in cubic metres per mole and reference_concentration in mol/m^3. Pass one coefficient or one per material. List the driving fields in the study or supply an existing solution on the same volume in options. The static mechanical response is one-way. See examples/multiphysics/solid-mechanics/electrothermal-actuator."},
        {"mpforce","Sum solid reactions or integrate fluid forces on a boundary.",
            R"HELP(matrix total_force=mpforce(expanded,"anchor"); display(total_force);)HELP",
            "Returns one row in newtons, in coordinate order. For a flow result it integrates the force of the fluid on the selected wall. A shared support node contributes once within a selection. Inspect reaction_force and reaction_moment for the whole solid. See examples/multiphysics/solid-mechanics/cantilever-beam."},
        {"mpslice","Cut a three-dimensional solved volume by a coordinate plane.",
            R"HELP(mpslice(expanded,options(plane="xy",position=0.5,quantity="von_mises"));)HELP",
            "Use xy, xz or yz and a position in reference metres. In a flow solution use planar=true for a face-on section. Choose displacement, stress_xx, strain_xy, principal_stress_1 or von_mises. Use mpplot with clip=\"below\" or \"above\" for a cutaway. A display deformation_scale changes coordinates only in the view. See examples/multiphysics/solid-mechanics/composite-elastic-block."},
        {"mpunknown","Declare a weak field or a single global unknown.",
            R"HELP(record vari_grid=cadmesh(cadrectangle(0,0,1,1),0.35);
record vari_model=mpcomponent(mpmodel("Poisson"),"sheet",vari_grid);
vari_model=mpselect(vari_model,"rim","boundary");
vari_model=mpunknown(vari_model,"u",options(initial=0));)HELP",
            "Use a distinct name for each real coordinate. Choose region, boundary, interface or global as location. Give the selection for a restricted field and use coherent SI units. Each global unknown has one equation."},
        {"mpweak","Add one integrated term to a weak residual.",
            R"HELP(vari_model=mpweak(vari_model,"u",options(value="-1",dx="u_x",dy="u_y"));)HELP",
            "The test function multiplies value and its derivatives multiply dx, dy and dz. Terms add. Use u_t for time, u_x for a spatial derivative, and location and selection to integrate a boundary or interface term."},
        {"mpessential","Prescribe values on selected nodes of a weak field.",
            R"HELP(vari_model=mpessential(vari_model,"u","rim",0);)HELP",
            "Supply a constant or an expression in coordinates, time and parameters. The default location is boundary. Prescribed rows replace the corresponding residual equations."},
        {"mpweaksolve","Solve a coupled weak study and return its fields and diagnostics.",
            R"HELP(record vari_sol=mpweaksolve(vari_model,options(check_tangent=true));
display(vari_sol.integral,vari_sol.tangent_error);)HELP",
            "Select newton, segregated, newton_krylov or petsc with the optional backend. Give increasing times for backward Euler and adaptive=true for step doubling. For stationary continuation set continuation and parameters. Select another field with mpresult."},
        {"mplaw","Declare a scalar or tensor material property in a weak model.",
            R"HELP(record vari_mat=mplaw(vari_model,"cond",options(unit="W/(m*K)",values=[2,0,0,1]));)HELP",
            "Reference tensor entries as cond_11, cond_12 and so on. Choose values, formula or temperatures with samples. Set input to a temperature field in K. Use expected_unit to check dimensions and interpolation for linear or pchip tables."},
        {"mplink","Connect two fields through a conservative exchange or a one-way load.",
            R"HELP(record vari_pair=mpcomponent(vari_model,"other",cadmesh(cadrectangle(0,0,1,1),0.25));
vari_pair=mpunknown(vari_pair,"v",options(initial=0));
vari_pair=mpweak(vari_pair,"v",options(value="v"));
vari_pair=mplink(vari_pair,"u","v",options(rate=2,mode="exchange"));
record vari_heat=mpweaksolve(vari_pair);
display(vari_heat.link_rates);)HELP",
            "Exchange uses the transpose of the transfer map for the return load. Supply source_boundary and target_boundary for region traces. Use one_way to drive the target alone or mean to drive it from a source average on a separate domain."},
        {"mpweakproduct","Add a multiplication table product to weak residual rows.",
            R"HELP(algebra VariComplex=builtin_algebra("complex");
record vari_z=mpcomponent(mpmodel("Complex field"),"sheet",vari_grid);
vari_z=mpunknown(vari_z,"zr",options(initial=1));
vari_z=mpunknown(vari_z,"zi",options(initial=0));
vari_z=mpweakproduct(vari_z,"zr,zi","zr,zi","zr,zi",VariComplex,options(scale=1));)HELP",
            "List output rows, left fields and right fields in basis order before the built-in or user-defined algebra. Scale multiplies the contribution. Use separate fields to preserve nested product grouping."},
        {"mpverify","Compare a spatial P1 solution with a continuous reference.",
            R"HELP(record vari_report=mpverify(vari_sol,"0");
display(vari_report.report);)HELP",
            "Provide an expression in x, y, z and t. Options field and time select the coordinate and reference time. The L2 norm uses element quadrature. max_error is the largest absolute nodal difference. The JSON report can be stored with the model."},
        {"mporder","Estimate convergence order from positive sizes and errors.",
            R"HELP(real vari_order=mporder([0.5,0.25,0.125],[0.25,0.0625,0.015625]);
assert(abs(vari_order-2)<1e-10);)HELP",
            "Pass equal-length vectors with at least two distinct sizes. The slope is fitted in log space to all supplied pairs. Inspect monotone error decay and repeat the refinement to check the observed regime."},
        {"mpmotion","Move a triangular or tetrahedral mesh and test its geometric conservation.",
            R"HELP(record move_grid=cadmesh(cadrectangle(0,0,1,1),0.32);
record cavity_model=mpcomponent(mpmodel("Moving square"),"square",move_grid);
record wall_motion=mpmotion(cavity_model,options(times=[0,0.1,0.2],x="t*x"));
display(wall_motion.measure,wall_motion.gcl_error);)HELP",
            "Supply total displacement in metres at reference x, y, z and time t. Omit boundary for the whole exterior. Choose laplace or elastic smoothing. Set remesh_quality to request conforming local refinement between frames. Check min_jacobian, min_quality, remeshes and quality_history."},
        {"mpmovingtransport","Advance conserved bulk and surface fields on moving meshes.",
            R"HELP(record moving_dye=mpmovingtransport(cavity_model,options(times=[0,0.1,0.2],x="t*x",
    initial=1,surface_initial=0,diffusion=0.01,adsorption=0.05,desorption=0.02));
display(moving_dye.bulk_inventory,moving_dye.surface_inventory);)HELP",
            "Use the square in mpmotion. Supply initial or surface_initial, or both. Velocity is relative to the moving mesh. Surface and volume exchange equal and opposite amounts. Use algebra with equal-width coordinate rows for independent components."},
        {"mpdynamics","Integrate an elastic body or compute modes and harmonic response.",
            R"HELP(record strip_model=mpselect(cavity_model,"body","region");
strip_model=mpselect(strip_model,"base","boundary",options(box=[0,0,0,1,0,0]));
strip_model=mpmaterial(strip_model,"elastic","body",options(young_modulus=1000,poisson_ratio=0.25,density=2));
strip_model=mpphysics(strip_model,"solid_mechanics","u",options(body_force=[1,0]));
strip_model=mpboundary(strip_model,"u","base","fixed");
record vibration=mpdynamics(strip_model,options(times=[0,0.01,0.02],mass_damping=0.1));
display(vibration.energy_history);)HELP",
            "Use the square from mpmotion with solid_mechanics. Transient studies use Newmark at spectral_radius=1 and generalised alpha below one. Choose type=modal with count, or type=harmonic with frequencies in Hz. Positive tension selects transverse membranes."},
        {"mpale","Compute fluid flow on a prescribed moving mesh.",
            R"HELP(record slosh_model=mpselect(cavity_model,"water","region");
slosh_model=mpselect(slosh_model,"rim","boundary");
slosh_model=mpmaterial(slosh_model,"liquid","water",options(density=1,dynamic_viscosity=0.1));
slosh_model=mpphysics(slosh_model,"laminar_flow","v");
slosh_model=mpboundary(slosh_model,"v","rim","moving_wall");
record slosh=mpale(slosh_model,options(times=[0,0.05,0.1],x="0.1*t*t",scheme="bdf2"));
display(slosh.max_speed,slosh.min_jacobian);)HELP",
            "Use the square in mpmotion. Specify the mesh displacement and assign moving_wall where the liquid follows a wall. The scheme is be or bdf2 on fixed connectivity. Trace physical paths with mppathline."},
        {"mpfsi","Couple an incompressible fluid to an elastic structure in both directions.",
            R"HELP(record wet_model=mpselect(cavity_model,"water","region");
wet_model=mpselect(wet_model,"seal","boundary",options(box=[0,1,0,1,1,0]));
wet_model=mpselect(wet_model,"feed","boundary",options(box=[0,0,0,1,0,0]));
wet_model=mpmaterial(wet_model,"liquid","water",options(density=1,dynamic_viscosity=1));
wet_model=mpphysics(wet_model,"creeping_flow","v");
wet_model=mpboundary(wet_model,"v","feed","pressure",options(value=1));
record lid_model=mpcomponent(mpmodel("Elastic lid"),"lid",cadmesh(cadrectangle(0,1,1,0.2),0.2));
lid_model=mpselect(lid_model,"layer","region");
lid_model=mpselect(lid_model,"seal","boundary",options(box=[0,1,0,1,1,0]));
lid_model=mpselect(lid_model,"back","boundary",options(box=[0,1.2,0,1,1.2,0]));
lid_model=mpmaterial(lid_model,"pad","layer",options(young_modulus=1000,poisson_ratio=0,density=1));
lid_model=mpphysics(lid_model,"solid_mechanics","w");
lid_model=mpboundary(lid_model,"w","back","fixed");
record pair_result=mpfsi(wet_model,lid_model,options(fluid_boundary="seal",solid_boundary="seal"));
display(pair_result.force_error,pair_result.work_error);)HELP",
            "Start with the square in mpmotion. The two boundaries must coincide with opposite normals. Leave the shared wall free of other conditions. Omit times for a steady solve. Choose aitken or condensed interface newton. Compare the transferred forces and work."},
        {"mpfsibenchmark","Run a Turek–Hron elastic beam benchmark.",
            R"HELP(record steady_beam=mpfsibenchmark("FSI1",options(level=0));
display(steady_beam.tip,steady_beam.drag,steady_beam.lift);)HELP",
            "FSI1 is stationary. FSI2 starts from rest with a smooth inlet ramp. Its default short time grid checks startup only. Choose level 0, 1 or 2. Tip is in metres. Drag and lift in N include the cylinder and beam."},
        {"mpions","Solve a one-dimensional ion transport problem and display it on a planar mesh.",
            R"HELP(record ion_view=cadmesh(cadrectangle(0,0,1,1),0.2);
record ion_run=mpions(ion_view,"nernst",options(left=100,right=10));
display("Equilibrium (mV)",1000*ion_run.metrics.equilibrium);)HELP",
            "Use nernst, diffusion, electrode, double_layer, pnp or electroosmosis. Set length in metres and concentrations in mol/m^3. Refine intervals for profile accuracy. The mesh controls display. Read traces.distance and the corresponding profile, or call mpplot on a field."},
        {"mpmembrane","Evolve independent capacitive membrane patches on a triangle mesh.",
            R"HELP(record patch_grid=cadmesh(cadrectangle(0,0,1,1),0.2);
record patch_run=mpmembrane(patch_grid,"passive",options(current=1,cm=1,duration=10));
display("Probe voltage (mV)",patch_run.metrics.final_voltage);)HELP",
            "Choose passive, voltage_clamp, hodgkin_huxley or markov. Use ms, mV, uA/cm^2 and uF/cm^2. traces.time_ms indexes the probe at minimum x. The saved field times are in seconds. A clamp jump contributes charge over one step."},
        {"mpcell","Study ion transport, compartment exchange or swelling in a tetrahedral volume.",
            R"HELP(record cell_grid=cadmesh(cadsphere(0,0,0,5),1.5);
record cell_run=mpcell(cell_grid,"calcium",options(steps=40,frames=11));
display("Relative mass error",cell_run.metrics.mass_error);)HELP",
            "Use calcium, nucleus, branched, coupled, swelling or resolved. Use seconds. Geometry units default to micrometres except for resolved PNP, which defaults to nanometres. Supply two nested fragmented volumes for nucleus and coupled. Read metrics for balances and traces for compartment means."},
        {"mpflowrate","Integrate outward volume flow through a selected boundary.",
            R"HELP(record duct_mesh=cadmesh(cadrectangle(0,0,2,1),0.28);
record duct=mpcomponent(mpmodel("Duct"),"channel",duct_mesh);
duct=mpselect(duct,"all","region");
duct=mpselect(duct,"left","boundary",options(box=[0,0,0,0,1,0]));
duct=mpselect(duct,"right","boundary",options(box=[2,0,0,2,1,0]));
duct=mpmaterial(duct,"liquid","all",options(density=1,dynamic_viscosity=1));
duct=mpphysics(duct,"creeping_flow","flow");
duct=mpboundary(duct,"flow","left","normal_pressure",options(value=16));
duct=mpboundary(duct,"flow","right","normal_pressure",options(value=0));
record running=mpsolve(mpstudy(duct,"flow",options(type="transient",times=[0,0.1,0.2],step=0.05)));
display(mpflowrate(running,"right"));)HELP",
            "Positive flow leaves the domain. The SI result in cubic metres per second includes planar thickness. Check balance and divergence separately. See examples/multiphysics/fluid-flow/plane-poiseuille-flow."},
        {"mpframe","Select a saved fluid, motion or structural snapshot using a one-based index.",
            R"HELP(record middle_frame=mpframe(running,2);
display(middle_frame.time,middle_frame.max_speed);)HELP",
            "Use the transient duct in mpflowrate. Frame 1 holds the initial values. Requested times select frames. Internal steps can be shorter. Use mpresult on a snapshot for the corresponding transported field."},
        {"mpstreamline","Trace curves tangent to a saved velocity field.",
            R"HELP(record paths_now=mpstreamline(running,[0.1,0.25;0.1,0.75],options(step=0.02));
display(paths_now.offsets);)HELP",
            "Use the duct in mpflowrate. Each seed is one row of reference coordinates in metres. The step is arc length in metres. Choose direction forward or backward. The offsets give one-based starts followed by the first unused row. Read points and speed. A path stops at a wall, stagnation point or max_steps."},
        {"mppathline","Integrate particle trajectories through consecutive fluid snapshots.",
            R"HELP(record particles=mppathline(running,[0.2,0.5],options(step=0.005));
display(particles.points(end,:));)HELP",
            "Use the transient duct in mpflowrate. The step is in seconds. Velocity is quadratic in position and linearly interpolated between saved frames. Compare more frequent output and smaller particle steps independently. Inspect points, times, speed and offsets."},
        {"mpbalance","Read the signed final conservation defect of one field.",
            R"HELP(real heat_defect=mpbalance(a);)HELP",
            "The defect includes sources, net inward transfer, applied supplies and reactions, less the discrete storage rate for a transient study. Select other fields with mpresult. Compare with the physical transfer scale. Use balance_history for intermediate saved states."},
        {"mpevent","Change a parameter at a time or a crossing of the field mean.",
            R"HELP(record timing=mpcomponent(mpmodel("Pulse"),"sheet",cadmesh(cadrectangle(0,0,1,1),0.3));
timing=mpselect(timing,"domain","region");
timing=mpmaterial(timing,"solid","domain");
timing=mpparameter(timing,"power",2,"W/m^3");
timing=mpphysics(timing,"heat_transfer","T",options(initial=300,capacity=1,conductivity=1,source="power"));
timing=mpevent(timing,"off",options(time=0.5,parameter="power",value=0));
record clock_study=mpstudy(timing,"T",options(type="transient",method="bdf",
    end_time=1,output_times=[0,0.5,1]));
record timed=mpsolve(clock_study);)HELP",
            "The pulse raises the insulated sheet temperature by 1 K before power switches off. Add period to repeat a timed event. For a rising threshold replace time by field, threshold and direction=1. The adaptive domain solver records post-event frames and reports event_times and event_indices. See examples/multiphysics/study-controls/threshold-controlled-heater."},
        {"mpsweep","Solve a study for several values of one or more parameters.",
            R"HELP(record powers=mpsweep(timing,"power",[1,2,4],clock_study);
display(powers.parameters,powers.table);)HELP",
            "Use the same model that created the study. Pass a comma-separated list and one matrix column per parameter for multiple axes. Use continuation=true for a stationary sweep with warm starts. See examples/multiphysics/study-controls/conductivity-sweep."},
        {"mpsave","Save a transient domain state for a later restart.",
            R"HELP(mpsave(timed,"pulse.mpstate");)HELP",
            "Use a new path or explicitly request options(overwrite=true). The versioned file stores the model, final field values, parameters and study settings. Save the primary velocity field for a transient flow restart. It retains requested frames and resumes from the final state with a backward Euler step. See examples/multiphysics/study-controls/simulation-restart."},
        {"mpload","Read and validate a saved multiphysics state.",
            R"HELP(record restored=mpload("pulse.mpstate");)HELP",
            "Supply a file created by mpsave. Check its version and integrity by loading it before resuming. Use trusted files only."},
        {"mpresume","Continue a transient domain study from a saved state.",
            R"HELP(record continued=mpresume(restored,options(end_time=2,output_times=[1,1.5,2]));
display(continued.times);)HELP",
            "Choose an end time after the saved time. Integration restarts with fresh step history. Compare against a continuous run within numerical tolerance. Events at the saved time have already been applied."},
        {"mpconvert","Convert a real scalar between compatible physical units.",
            R"HELP(real metres=mpconvert(1000,"mm","m"); display(metres);)HELP",
            "Supply the value, source unit and target unit. Use * for products, / for division and ^ for integer powers. Incompatible dimensions are rejected. Use K for absolute temperatures. See docs/multiphysics-modelling.md."},
        {"meshclosest|meshprobe|meshslice|meshray|meshcontains|meshintersect","Query real meshes, full-coordinate fields and intersections.","record p=meshprobe(mesh,points); record cut=meshintersect(mesh1,mesh2);","Bounded BVH projection/ray/probe/slice queries retain face provenance and complete field coordinates. Closed real3D solid classification and triangle-mesh intersections report boundary/point/segment/coplanar overlap explicitly, with scaled tolerance semantics. No certified Boolean-solid claim is made. See specs/mesh_queries_v0_2.txt and mesh_intersections_v0_2.txt."},
        {"intrinsicgeometry|tensorcovariant|charttransition|chartatlas|atlasgeometry|atlastransition|codifferential|formlaplacian|formpullback","Compute native intrinsic tensors, atlas transitions and differential forms.","record a=intrinsicgeometry(metric,point,options(connection=connection,frame=frame));","Explicit dimensions/metric/connection/variance conventions retain curvature, torsion, covariant derivatives, moving frames and directed atlas transition paths. Variable metric form jets and native analytic map derivatives support Hodge/codifferential/Laplacian/pullback compositions. See specs/intrinsic_geometry_v0_2.txt, chart_atlas_v0_2.txt and form_pullback_v0_2.txt."},
        {"saveplottemplate|loadplottemplate|linkcamera|fieldprobe|fieldslice","Reuse styles, link3D cameras and inspect retained fields.","saveplottemplate(\"style.json\");loadplottemplate(\"style.json\");linkcamera([1,2]);","Data-only versioned styles retain all label/LaTeX flags without changing samples.3D camera links are separate from2D linkaxes. Field probes/slices interpolate only saved spatial data and retain1..64 coefficients. Native SVG/PDF use lazy mathematical vector typography with outlined SVG glyphs. See specs/plot_templates_and_queries_v0_2.txt."},
        {"bar|histplot","Draw filled native bars or histogram bins.","bar(x,y,options(width=.8,baseline=0));histplot(samples,edges);bar(histogram(samples,edges),options(density=1));","Unequal bin widths and signed bar endpoints remain exact. Density uses the histogram normalization; native2D meshes export through existing figure/PNG/SVG/PDF/subplot paths. Settings accept width in(0,1], baseline and density0/1. Bin/point/cancellation budgets apply."},
        {"filter","Apply a causal digital filter with real coefficients.",R"HELP(matrix result=filter([0.5,0.5],[1],[1,2,3]);)HELP","Use filter(b,a,x[,options(initial_state=...)]). Numerator and denominator are real vectors; a(1) must be nonzero. Direct-form-II-transposed filtering normalizes coefficients by a(1), starts at zero state by default and retains the sample type and vector order. Real coefficients act on each coordinate of an algebra-valued signal. See Signal Processing."},
        {"filterstate","Filter samples and return the final streaming state.",R"HELP(record block=filterstate([0.5,0.5],[1],[1,2,3]);)HELP","Use filterstate(b,a,x[,options(initial_state=...)]). The result includes values, final_state and method. Reuse final_state as the next block's initial_state to obtain the causal response of a continuous signal. The state contains max(numel(a),numel(b))-1 sample-valued entries."},
        {"filtfilt","Filter forwards and backwards with zero phase.",R"HELP(matrix y=filtfilt([0.5,0.5],[1],ones(1,20));)HELP","Forward/reverse filtering uses odd endpoint reflection and finite steady initial conditions. Optional padding is measured in samples; default is three times the filter order. The signal must be longer than padding. The effective squared magnitude response changes the gain; unresolved steady states and nonfinite results are errors. Supports real coefficients and algebra-valued samples."},
        {"butter","Design a digital Butterworth IIR filter.",R"HELP(record d=butter(3,[10,25],options(fs=100,type="bandpass"));)HELP","Use butter(order,cutoff[,options(fs=2,type=\"low\")]). Select low, high, bandpass or bandstop. Supply one cutoff for low/high and two increasing cutoffs for band filters, strictly between zero and fs/2. Result contains b and a coefficients. Verify its response with freqz; band transformations increase the final polynomial degree."},
        {"fir1","Design a windowed finite impulse response filter.",R"HELP(record d=fir1(32,8,options(fs=100,type="low",window="hamming"));)HELP","Use one cutoff for low/high or two increasing cutoffs for bandpass/bandstop, in sampling-frequency units (default fs=2). Windowed-sinc design produces coefficients b and a=[1]. The FIR order controls the number of taps (order+1). Verify gain and attenuation with freqz."},
        {"cheby1","Design a Chebyshev type I digital IIR filter.",R"HELP(record d=cheby1(4,1,12,options(fs=100,type="low"));)HELP","Call cheby1(order,ripple,cutoff[,options(fs=2,type=\"low\")]). Ripple is the allowed passband ripple in decibels. Use low, high, bandpass or bandstop and supply the corresponding cutoff frequency or pair. Use the returned b and a with filter or freqz."},
        {"cheby2","Design a Chebyshev type II digital IIR filter.",R"HELP(record d=cheby2(4,40,20,options(fs=100,type="low"));)HELP","Call cheby2(order,attenuation,cutoff[,options(fs=2,type=\"low\")]). Attenuation is the positive stopband attenuation in decibels. Use low, high, bandpass or bandstop with frequencies in the same units as fs. The returned record contains b and a."},
        {"ellip","Design an elliptic digital IIR filter.",R"HELP(record d=ellip(4,1,40,12,options(fs=100,type="low"));)HELP","Call ellip(order,ripple,attenuation,cutoff[,options(fs=2,type=\"low\")]). Ripple (0,60] and stopband attenuation (0,200] use dB; attenuation must exceed ripple. Supports low/high/bandpass/bandstop from a bounded stable elliptic prototype with numerical validation of rounded coefficients."},
        {"iirnotch","Design a narrow IIR band-rejection filter.",R"HELP(record d=iirnotch(25,10,options(fs=100));)HELP","Call iirnotch(frequency,quality[,options(fs=2)]). Frequency is strictly inside the Nyquist interval and quality is positive. The response has a zero at the selected frequency. Use freqz to inspect the resolved response."},
        {"iirpeak","Design a narrow IIR band-pass peak filter.",R"HELP(record d=iirpeak(25,10,options(fs=100));)HELP","Call iirpeak(frequency,quality[,options(fs=2)]). Frequency is strictly inside the Nyquist interval; quality controls selectivity. Use freqz to inspect the peak and bandwidth."},
        {"freqz","Evaluate a digital filter's complex frequency response.",R"HELP(record r=freqz([0.5,0.5],[1],[0,20,50],options(fs=100));)HELP","Use freqz(b,a[,count_or_frequency_vector[,options(fs=2)]]). The default count is 512 on the half-open interval from zero to Nyquist. An explicit frequency vector chooses the locations. Result fields are frequency, real, imag, magnitude and phase (radians)."},
        {"impz","Evaluate a finite prefix of a digital filter's impulse response.",R"HELP(matrix h=impz([0.5,0.5],[1],8);)HELP","Use impz(b,a[,n]). The column-vector output is the causal response to a unit impulse followed by zeros, from zero filter state. A finite prefix does not establish stability of an arbitrary IIR denominator."},
        {"resample","Change the sampling rate by a positive rational factor.",R"HELP(matrix y=resample([1,2,3,4],3,2,options(half_width=12));)HELP","Use resample(x,p,q[,options(half_width=12)]) for rate p/q times the input rate. Anti-alias filtering and fractional interpolation are combined, with the first output at the original time origin. Returns ceil(numel(x)*p/q) samples and preserves vector orientation and algebra type."},
        {"decimate","Reduce the sampling rate using anti-alias filtering.",R"HELP(matrix y=decimate([1,2,3,4,5,6],2,options(half_width=12));)HELP","Use decimate(x,q[,options(half_width=12)]). Equivalent to resample(x,1,q). Anti-alias filtering attenuates frequencies above the reduced Nyquist limit. Returns ceil(numel(x)/q) values, retaining vector orientation and algebra type."},
        {"spectrogram","Compute a short-time Fourier transform and spectrogram.",R"HELP(record S=spectrogram([1,0,1,0,1,0],options(segment=3,overlap=1,nfft=5));)HELP","Uses complete coverage with optional centred zero padding and padded final frame. Result stores real, imag, power, frequency, time and reconstruction metadata. Spectra are frequency rows by time columns. Use fs and explicit window, segment, overlap, nfft or detrend settings; see Signal Processing."},
        {"istft","Reconstruct real samples from a checked STFT record.",R"HELP(record S=spectrogram([1,2,3,4,5,6],options(segment=5,overlap=3)); matrix x=istft(S);)HELP","Weighted overlap-add reconstructs the original sample support, subject to a nonzero covering window. Default STFT detrend=none permits round-trip reconstruction. Removed trends cannot be inferred from transformed data. Preserve the transform's record metadata."},
        {"cpsd","Estimate the cross power spectral density.",R"HELP(record C=cpsd([1,2,1,0],[0,1,2,1],options(segment=4));)HELP","Uses complete Welch-style segments and a named window with cross convention conjugate(X)*Y. Returns frequency, real, imag, power_x, power_y and coherence. Supply matching sample vectors and explicit fs where needed."},
        {"mscohere","Estimate magnitude-squared spectral coherence.",R"HELP(record C=mscohere([1,2,1,0],[0,1,2,1],options(segment=4));)HELP","Reports coherence by frequency, based on the averaged cross density and two auto spectra. Values are bounded by zero and one. Requires matching sampled real or supported split-complex signals, with the same Welch options as cpsd."},
        {"peakprops","Calculate peak prominence, width and refined location.",R"HELP(record p=peakprops([0,1,0,2,0]);)HELP","Select peaks with options min_height, min_distance, min_prominence, min_width, max_width, relative_height and fs. Topographic prominence and interpolated crossings provide widths. Plateaus retain deterministic indices and midpoint metadata; see findpeaks."},
        {"dwt","Compute a one-level discrete wavelet decomposition.",R"HELP(record w=dwt([1,2,3,4],"db2",options(boundary="periodic"));)HELP","Use dwt(x[,wavelet[,options(boundary=\"periodic\")]]). Haar (db1), db2 and db4 are supported. Choose periodic or zero boundary extension. Result retains coefficients, lengths and inverse metadata. Coefficients retain the sample algebra. Use idwt to reconstruct."},
        {"idwt","Reconstruct samples from a one-level wavelet decomposition.",R"HELP(matrix x=idwt(dwt([1,2,3,4],"haar"));)HELP","Pass the complete dwt result. The inverse uses its wavelet, extension, packing and original sample metadata to return the original sample length, orientation and algebra type."},
        {"wavedec","Compute a multilevel discrete wavelet decomposition.",R"HELP(record w=wavedec([1,2,3,4,5,6,7,8],2,"db2");)HELP","Call wavedec(x,levels[,wavelet[,options(boundary=\"periodic\")]]). Packed coefficients are ordered [A_L,D_L,...,D1], with lengths and metadata needed to reconstruct and recover the original count. Supported wavelets are Haar/db1, db2 and db4; boundary is periodic or zero."},
        {"waverec","Reconstruct samples from a wavelet decomposition record.",R"HELP(matrix x=waverec(wavedec([1,2,3,4,5,6,7,8],2,"haar"));)HELP","Use the complete decomposition record, retaining lengths, levels, wavelet, boundary, original count and row-vector flag. Reconstructs coordinates independently for algebra-valued signals."},
        {"distpdf","Evaluate a probability density or discrete mass.","matrix p=distpdf(\"normal\",x,options(location=0,scale=1));","Choose one of seventeen supported continuous/discrete distributions. Scalar or real matrix inputs retain their shape. Discrete mass is zero away from integer support. The family and named parameters must be valid, and results must remain finite. See the Statistics toolbox."},
        {"distcdf","Evaluate a cumulative distribution probability.","matrix p=distcdf(\"student_t\",x,options(df=5));","The CDF evaluates probability at or below x, with floor semantics for discrete distributions. Use the same family and named shape, location and scale parameters as distpdf. See the Statistics toolbox and specs/signal_statistics_extensions_v0_2.txt."},
        {"distinv","Evaluate inverse cumulative distribution quantiles.","matrix q=distinv(\"student_t\",[.025,.5,.975],options(df=5));","Use probabilities strictly inside (0,1). A discrete quantile is the smallest integer whose CDF reaches the given probability; its native bracket is bounded. Finite binary64 output is required."},
        {"distrand","Draw reproducible random samples from a probability distribution.","record draws=distrand(\"normal\",1,1000,options(location=0,scale=1,seed=42));","Returns values,seed,distribution and method. Omitting the seed draws and reports a session-derived seed. Cross-platform bit-identical sampling is not promised."},
        {"bootstrap","Resample real observations and compute bootstrap intervals.",R"HELP(record b=bootstrap(samples,options(statistic="mean",replicates=500,
    method="iid",confidence=.95,seed=42));)HELP","Supports native built-in statistics mean, median, variance, stddev, min, max and rms; native fixed-shape custom callbacks and independent or moving/circular/stationary block methods retain reproducible streams and shared work bounds. The extended intervals are percentile or basic. Choose a sampling/dependence model and block length before interpreting bounds. See the Statistics toolbox."},
        {"basins|lyapunovscan|branchplot","Explore native attraction basins, Lyapunov grids and refined branches.","record b=basins(model,initial_rows,options(...));branchplot(branch);","Finite-horizon clusters, escape/unresolved/failure regions, Lyapunov curves/heatmaps and longer/tighter verification produce candidate evidence. Automatic fold/Hopf/flip refinements link accepted markers to their source branch. See specs/discovery_workflows_v0_2.txt and continuation_refinement_v0_2.txt."},
        {"odemultistartfit|odeprofilefit|odefitbootstrap|pdemultistartfit|pdeprofilefit|pdefitbootstrap","Run checkpointed native solver refit ensembles.","record r=odemultistartfit(model,guesses,...,options(checkpoint=\"fits.json\"));","Native Ceres/inference scheduling shares CPU grants and atomic completed-task ledgers. ODE sensitivities and explicitly labelled PDE finite differences have distinct contracts; bootstrap/profile settings and data remain runtime values for unchanged compiled models. See specs/solver_refits_v0_2.txt."},
        {"bvpsolve","Solve nonlinear ODE boundary problems by shooting or adaptive collocation.",R"HELP(record fit=bvpsolve(model,initial,options(knots=[0,.5,1],left=L,right=R,target=b,method="collocation",defect_tolerance=1e-5));
display(fit.boundary_residual,fit.defect_residual);)HELP","Supports coupled endpoint operators or a linear multipoint node_constraints matrix. BDF and Adams use multiple shooting. Collocation uses analytic native Jacobians and refines by sampled off-site ODE defects. These are numerical checks. See docs/multiple-shooting-boundary-values.md."},
        {"dimension_scales_shared","Retain shared uncertainty while selecting physical scales.",R"HELP(record s=symadvanced("dimension_scales",symexactmatrix("[1,0,1;0,1,-1]"),options(anchors=symexactmatrix("[1,2]"),anchor_lower=symexact("2"),anchor_upper=symexact("3"),anchor_dependence=symexactmatrix("[1;2]")));
mathdisplay(s.value);)HELP","Rows of anchor_dependence define anchor monomials in positive latent factors. Their lower and upper bounds share the same factors. Exact combined exponents preserve cancellation and yield certified scale intervals. See docs/shared-dimension-scale-uncertainty.md."},
        {"bayes_hmc","Sample a differentiable continuous posterior with native Hamiltonian Monte Carlo.",
            "record fit=bayes_hmc(@log_target,starts,options(step_size=.15,leapfrog_steps=12));",
            "Uses automatic first derivatives, randomized leapfrog trajectories, warmup step-size adaptation and split diagnostics. Inspect retained divergences and effective sample sizes."},
        {"bayes_hierarchical_hmc","Sample hierarchical group effects and correlated heteroscedastic Gaussian noise.",
            "record fit=bayes_hierarchical_hmc(observations,groups,starts,options(noise_design=H,noise_correlation=R));",
            "Infers a shared location, log group scale, log noise coefficients and noncentred group latent effects. Enter integer group labels starting at one and an optional positive-definite residual correlation."},
        {"bayes_slice","Sample a continuous posterior with native coordinate slice chains.",R"HELP(native function real log_target(real x) {return -.5*x*x-.125*x*x*x*x;}
record fit=bayes_slice(@log_target,[-2;-.5;.5;2],options(seed=14,scales=1,draws=2000));
display(fit.rhat,fit.bulk_ess);)HELP","Uses randomized finite stepping-out and bracket shrinkage, fixed positive widths, bounded support and compiled predictive callbacks. Rank-normalized split R-hat and ESS describe the retained chains. max_steps_out and max_shrinks bound each coordinate update. See docs/coordinate-slice-posterior.md."},
        {"bayes_metropolis","Sample a nonconjugate posterior with several native Metropolis chains and Gaussian or Student t proposals.",R"HELP(native function real log_target(real x) {return -.5*x*x-.125*x*x*x*x;}
record fit=bayes_metropolis(@log_target,[-2;-.5;.5;2],options(seed=14,warmup=500,draws=2000));
display(fit.rhat,fit.bulk_ess);)HELP","Supports hard bounds, warmup-only adaptation for random walks, replayable streams, rank-normalized split diagnostics and native posterior predictions. Use proposal_covariance to supply a full covariance. A proposal_center selects fixed Gaussian independence sampling with a Hastings correction."},
        {"bayes_gaussian_schedule","Select observation rows for a linear Gaussian experiment.","record d=bayes_gaussian_schedule(prior,H,noise,2); display(d.best_indices);","Enumerates all schedules of the requested size within a bounded candidate set. Each schedule uses its principal submatrix of the full noise covariance. Reports the selected one-based rows, expected information in nats and the numerical runner-up."},
        {"shapley_gaussian_quadratic","Allocate quadratic response variance among correlated Gaussian inputs.",
            "record s=shapley_gaussian_quadratic([0;0],[1,.5;.5,1],[0;0],[1,0;0,0]); display(s.effects);",
            "Supply the input mean, positive-definite covariance, linear coefficients and symmetric interaction matrix. Exact Gaussian moment formulas evaluated in binary64 account for nonzero means and correlations. Up to 10 inputs. See docs/quadratic-gaussian-shapley.md."},
        {"shapley_gaussian","Allocate response variance among correlated Gaussian inputs.",
            "record s=shapley_gaussian([1;2],[1,.5;.5,1]); display(s.effects);",
            "Enumerates all subsets for up to 12 inputs. Uses conditional mean variance for a linear scalar response and a positive-definite input covariance. Reports normalized effects and absolute variance contributions."},
        {"bayes_gaussian_hierarchical","Condition a Gaussian model with shared and experiment-local effects.",R"HELP(record trial_a=options(shared_design=1,local_design=1,observations=2,noise=1);
record trial_b=options(shared_design=1,local_design=1,observations=4,noise=1);
record fit=bayes_gaussian_hierarchical(0,1,1,(trial_a,trial_b));
display(fit.shared_mean,fit.local_means);)HELP","Uses supplied Gaussian prior covariance and within-experiment noise. Reports the joint posterior across all trained effects, with optional prediction for a new experiment and fresh local effect. See docs/hierarchical-gaussian-experiments.md."},
        {"bayes_linear_gaussian|bayes_gaussian_design","Update a continuous Gaussian prior and compare linear observation designs.",R"HELP(record fit=bayes_linear_gaussian(0,1,1,2,1);
display(fit.mean);)HELP","Uses dense positive-definite observation covariances. Reports posterior and predictive moments, log evidence and information gain."},
        {"bayes_adaptive_design","Plan outcome-dependent experiments for a finite Bayesian model.",
R"HELP(record plan=bayes_adaptive_design([1;1],[.8,.2;.2,.8],2,2,options(repeat=1));
display(plan.policy);)HELP","Supply one likelihood row per hypothesis with grouped experiment outcomes. Choose a horizon from one to six. The report lists the best first experiment and its policy tree. Histories use likelihoods that are conditionally independent given the hypothesis. See docs/adaptive-bayesian-experiment-design.md."},
        {"bayes_design","Compare experiments by expected information gain.",R"HELP(record designs=bayes_design([1;1],[.5,.5,1,0;.5,.5,0,1],2);
display(designs.information_gain);)HELP","Use one likelihood row per prior hypothesis. Columns group normalized outcome probabilities by design. The result gives information gain in nats, expected posterior entropy, predictive probabilities and the best design index."},
        {"bayes_discrete","Update an explicit finite set of hypotheses with log-likelihoods.",R"HELP(matrix biases=[0.25;0.75]; record fit=bayes_discrete([1;1],[log(0.25);log(0.75)],biases); display(fit.posterior);)HELP","Returns normalized posterior, log evidence and MAP index. Supply a candidate-coordinate matrix for weighted moments and an impossible mask for exactly zero likelihood."},
        {"predictionbands|propagateprediction|profileinterval|identifiability|coveragefit|structuralidentifiability","Report prediction uncertainty, identifiability and coverage evidence.","record bands=predictionbands(fit,options(...));","Known-noise Gaussian/lognormal/Student-t/Poisson models, future-observation/finite-grid simultaneous bands, native parameter ensembles, profile regions and independently generated dataset coverage have explicit assumptions. Exact affine-polynomial structural rank proofs are separate from practical multistart ambiguity and local covariance. See specs/inference_uncertainty_v0_2.txt."},
        {"evolve","Run native population search, checkpoints, islands and constrained finishing.","record r=evolve(objective,initial,options(checkpoint=\"search.json\",resume=1,...));","Version2 stores bounded numeric population/algorithm/RNG state without executable archive objects. Deterministic islands, integer-coordinate lattices, supported nonlinear constraints, distinct-basin native local refinement and supplied high-fidelity verification preserve bounds/constraints. Algorithm-specific exclusions remain explicit. See specs/evolution_sessions_v0_2.txt."},
        {"savearchive|loadarchive|archiveinfo|archiveartifact|migrateexperiment|experimentcatalog|catalogueentry|replayexperiment","Save typed research archives, query catalogues and explicitly replay.","savearchive(\"study.json\",result,options(...));record info=archiveinfo(\"study.json\");","Verified version2 adds bounded accepted source/import/RNG history, uniform scientific call/plot metadata, typed workspace snapshots and opt-in opaque artifacts. Loading executes nothing; explicit replay uses a fresh bounded session and captured import closure. v1 migration preserves the original document. Native binaries remain platform-tagged opaque data. See specs/research_archives_v0_2.txt."},
        {"cas|caspent|casdiff|cassubs|casreal|cascomplex|caspentnumeric|casmatrix|casmatmul|caslinsolve|casdet|cascode|casnumeric","Compute exact domain-aware ordered symbolic expressions.","record f=cas(\"sin(x)/x\",options(...));","The separate lazy CAS retains exact rational/domain snapshots, symbolic gamma, nonzero/positive assumptions, known/formal functions and chain rules, complex principal branches, central symbolic matrix equations and guarded native specialization. It never assumes associativity of Pentarnion products. See specs/domain_symbolics_v0_2.txt."},
        {"ndmatmul|ndsolve|ndinv|ndlu","Apply native batched N-D ordered products and real/complex LU operations.","record c=ndmatmul(a,b);record x=ndsolve(a,b);","Explicit axes/physical domains/shapes and singleton batch expansion remain checked. Real/complex pages reuse one rank/conditioning decomposition and independent residuals, with shared CPU/scratch bounds. Pentarnion products retain increasing inner-index order. See specs/batched_nd_products_v0_2.txt and nd_complex_linalg_v0_2.txt."},
        {"quantity|unitpow|unitconvert|unitvalues|unitinfo","Use exact SI dimensions, affine/log units and complete algebra magnitudes.","record length_q=unitpow(quantity(4,\"cm^2\"),1,2);","Rational dimensions, explicit absolute/delta temperatures, logarithmic references and real/complex/Pentarnion/native-element magnitudes have separate checked contracts. Ordered multiplication is retained and unsupported nonlinear dimensional operations reject. Equation-level unitcheck remains opt-in. See specs/physical_quantities_v0_2.txt."},
        {"odeadjoint|hybridadjoint","Compute native continuous adjoints, running/event costs and moving terminal jumps.","record a=odeadjoint(model,initial,options(objective=terminal,running_cost=running,...));","BDF/Adams use CVODES; ERK/ESDIRK use native ARKODE reverse integration with every accepted forward-step interpolant. The reported reverse_table states the continuous-adjoint table, including the bounded-abscissa ESDIRK reverse mapping. Hybrid event costs/saltation/transverse event times and simultaneous event priorities have explicit derivative contracts; nonsmooth/grazing ambiguity rejects. See specs/hybrid_saltation_v0_2.txt."},
        {"module_info|module_load","Inspect or explicitly preload a native numerical module.","record modules=module_info();module_load(\"science\");","A fixed catalogue controls absolute-path module loading and ABI checking. Inspection never loads a module. Studio has a shared Modules/Feature Rules browser, checked completion, static symbol/signature/source inspection and navigable retained error frames. See specs/editor_assistance_v0_2.txt."},
        {"export","Export a checked MATLAB or Python source bundle with explicit target adapters.","penta-export --target python --scientific-adapters input.p output_directory","Choose Export in Studio or use penta-export. Supported code includes ordered algebra operations, typed arrays, functions, value classes, collections, tables, scientific indexes, sampled graphics and numerical solvers. Enable scientific solver adapters for pdeflux on periodic line or rectangular grids. MP4 export uses FFmpeg in Python or VideoWriter in MATLAB. The compatibility report describes target dependencies and behaviour. Unsupported constructs produce a source diagnostic before a bundle is written. See specs/checked_export_v0_2.txt and examples/research-tools-and-studio/portable-code-export."},
        // END ROADMAP EXTENSION HELP
        {"nativearrays|statecoord","Compile fixed-shape real, Pentarnion or native-algebra matrices.",R"(native function matrix<2,2> square(matrix<2,2> A){return A*A;} matrix<H,1,2> q=[H.one,H.i]; plot(s.t,statecoord(s.q,3));)","Native arrays retain explicit shapes, immutable entry definitions and all coefficients in AD1/AD2/AD3 and ODE callbacks. Source indexing is MATLAB one-based column-major; the real C ABI is row-major cells then entry coefficients. statecoord selects a zero-based full real coordinate from an array-state series. See specs/native_arrays_v0_2.txt and examples/ordinary-differential-equations/native-array-callbacks."},
        {"masssolve","Solve time/state-dependent native mass operators with IDAS.",R"(record s=masssolve(rhs,mass,y0,yp0,options(t1=1,jacobian="analytic"));)","Solves M(t,y)*y'=f(t,y) without inverting a singular mass operator. Both source callbacks compile and cache natively; generated derivatives retain dM/dy*y'. Exact-zero initial mass columns select an algebraic mask, with local index-one validation and later partition-change rejection. This is not global index analysis. See specs/mass_operators_v0_2.txt and examples/differential-algebraic-equations/state-dependent-mass."},
        {"mechanicsdae","Solve regular moving or velocity-constrained Lagrangian mechanics.",R"(record s=mechanicsdae(L,g,q0,v0,options(constraint_mode="position",jacobian="analytic"));)","Native AD2/AD3 constructs acceleration-level index-one residuals and analytic Jacobians for nonlinear masses, g(t,q)=0 or d'Alembert g(t,q,v)=0. Initial constraints must be consistent and the constrained block regular. Reports reaction forces, drift, energy/power/work and trapezoidal work error. See specs/general_constrained_mechanics_v0_2.txt."},
        {"unitcheck","Validate equation-level coherent SI dimensions.",R"(record u=unitcheck(oscillator,options(t="s",x="m",v="m/s",omega="s^-1"));)","Checks saved typed function/ODE expressions, homogeneous array/algebra coefficients and output/input derivative dimensions. ODE RHS units must equal state/time. Optional solver units annotations do not alter numeric values or cache identity. Zero literals are dimensionally polymorphic; transcendental arguments must be dimensionless. Rational dimensions use exact numerator and denominator matrices. ODEs can take optional state and time scales for tolerance crossover diagnostics. See specs/equation_units_v0_2.txt."},
        {"help|lookfor|topics","Find help for a command or language keyword.",R"(help plot; help("odesolve"); lookfor "sensitivity";)","help topics lists the catalogue. lookfor searches names and descriptions. A function name prints its typed signature. Names in command-style help are literal topics, not evaluated variables."},
        {"run","Run a saved script in the Studio Command Window.",R"(run main.p; run "folder/my script.p"; run("main.p");)","Relative paths use the project folder, or the current source folder outside a project. Dirty open scripts are saved before execution; save conflicts block execution. File runs replace the workspace. This is a Studio command; use penta-run path.p from a system terminal."},
        {"input","Pause a foreground run and read a reply.",R"HELP(real amplitude=input("Enter an amplitude: ");
string label=input("Enter a label: ", "s");)HELP","input(prompt) reads one finite decimal number, including scientific notation, and retries invalid replies. input(prompt, \"s\") reads the line as literal text and accepts an empty reply. The supplied value is data. Enter submits and the same run resumes. Studio prompts in the Command Window and penta-run reads standard input. Ctrl+C cancels a waiting run in Studio. Prompts belong to foreground scripts, worksheets and commands. See examples/core-programming/command-window-input."},
        {"displayprogress","Show a progress message during a running calculation.",R"(displayprogress("Accepted",count,"of",target);)","Run this in a Studio source file or from penta-run. Values appear in the console as the calculation proceeds."},
        {"display","Print values without changing them.",R"(display("p =",p); display([1,100]);)","Arguments print in order in the same Command Window. Semicolons suppress automatic command-result echo, not display output."},
        {"clc|clear","Clear the transcript or workspace.","clc; clear; clear all; clear p q;","clc clears displayed output. clear removes variables, functions and model definitions; clear names removes selected bindings. These operations have distinct effects."},
        {"who|whos","Inspect workspace variables.","who; whos;","who lists names; whos includes types and shapes. Available after a file run and in the shared console workspace."},
        {"tic|toc","Measure execution wall time, excluding native compilation.","tic; ... toc; real seconds=toc();","tic restarts the session stopwatch. toc prints elapsed seconds; toc() returns them. Native compilation is excluded on cold and cached runs. A preceding tic is required."},
        {"use_algebra|gamma","Choose the normalized algebra context.",R"(use_algebra("A_gamma",gamma=1);)","Five coefficients use basis (1,i,j,k,ell). Algebra context is immutable for values; clear the existing command workspace before changing it. Parentheses and operand order remain significant."},
        {"algebras|algebra|element|builtin_algebra|import_algebra","Use native algebra families or a data-only multiplication table.",R"(algebra H=builtin_algebra("quaternion"); element<H> q=1+H.i+H.j; element p=element(H,[1,1,1,0]); algebra A=import_algebra("definition.json");)","Real/complex, quaternion/octonion/sedenion, dual/dual-quaternion, split/Clifford and matrix/Lie/Jordan presets retain immutable definitions and all real coefficients. H.i is distinct from legacy Pentarnion i. A real scalar embeds through the validated unit vector. Table imports require literal paths; import_algebra(metadata_json,products_csv_xlsx[,sheet]) accepts native numeric rows [left1,right1,output1,coefficient] with floating metadata and an empty products array. Quadratic JSON uses coefficient_domain=quadratic and a field object with radicand 2 and embedding positive_real. A coefficient pair [a,b] represents a+b*sqrt(2) with exact rational entries. Imports execute neither source nor spreadsheet formulas. See docs/exact-quadratic-algebra.md, NATIVE_ALGEBRAS_GUIDE.txt, specs/native_algebras_v0_2.txt and examples/algebra-and-identities/native-algebras/project.pprj."},
        {"algebra_info|algebra_basis|algebra_coefficients|algebra_norm|algebra_json|algebra_products","Inspect a native algebra definition or complete element coordinates.",R"(record info=algebra_info(H); element e=algebra_basis(H,1); matrix c=algebra_coefficients(q); display(algebra_norm(q));)","Property evidence distinguishes exact proof, numerical checks, user declarations and unknown capabilities. coeff(q,index0) and algebra_basis use zero-based indices. algebra_norm is the Euclidean coordinate norm; norm2 requires an explicit positive metric and does not imply norm composition. Legacy whole-element exp requires a unit and exactly proved power associativity. See help(\"sin\") for algebra-valued trigonometry. algebra_json exports portable zero-based JSON; algebra_products exports one-based numeric sparse rows for native CSV/XLSX."},
        {"algebra_check_gamma1","Compare all 25 ordered basis products with the exact gamma=1 Pentarnion law.",R"(algebra A=import_algebra("table.json"); record comparison=algebra_check_gamma1(A); display(comparison);)","Use an imported five-coordinate quadratic table. This check uses exact rational and radical coordinates. Its report identifies changed ordered basis pairs even when their embedded floating-point coefficients coincide. Run examples/algebra-and-identities/exact-quadratic-algebra/exact-quadratic-algebra.p for the comparison, exact associator and separate numerical ODE checks."},
        {"algebra_leftop|algebra_rightop|algebra_solveleft|algebra_solveright","Solve explicitly ordered native algebra equations with rank/residual safeguards.",R"(element x=solveleft(a,b); element y=solveright(a,b); record r=algebra_solveleft(a,b,options(condition_limit=1e12)); matrix L=algebra_leftop(a);)","solveleft solves a*x=b; solveright solves x*a=b. Real operator matrices act on coefficient columns. Reports provide has_solution,solution,status,rank,condition/availability and relative_residual/availability. Only an accepted unique equation solution is returned. inv(a) verifies a reciprocal and has a different contract, especially for sedenion zero divisors. Native compiled whole-element division/solve calls currently reject; native real scalar division remains supported."},
        {"pentarnion|integer|real|string|matrix|vector|realmatrix|pentarnionmatrix|record|tuple|callback|complex|logicalmatrix","Declare typed values.",R"(pentarnion p=1+i+j; real a=2.0; matrix A=[1,2;3,4]; record r=options(rate=2);)","Matrices/vectors have real or Pentarnion elements and bounded 2D shapes. Explicit complex scalars use complex(a,b), keeping imaginary units distinct from the algebra basis i. Records expose named fields; tuples support typed multiple outputs."},
        {"boolean","Declare a true or false scalar.","boolean enabled=true; if(enabled){display(enabled);}","Use boolean variables for conditions, equality and logical operators. Integer expressions must evaluate to 0 or 1 when assigned to a boolean. Boolean values print as true or false and keep their type in the saved workspace."},
        {"if|else|true|false","Conditional execution.","if(x>0){display(x);}else{display(0);}","Conditions are scalar real/integer truth values. && and || short-circuit. Array comparisons produce masks; use an explicit reduction for a scalar condition."},
        {"for|while|break|continue","Run bounded loops.","for(n=1:10){display(n);} while(x<10){x=x+1;}","for iterates real ranges/vectors. break exits a loop; continue advances it. Local declarations are scoped to the loop body. Operation and cancellation limits still apply."},
        {"function|return|void","Define a typed function.","function real square(real x){return x*x;}","Define functions before calling them. Parameters and locals are typed; multiple outputs use function [real a,real b] f(...){return ..., ...;}. General interpreted functions may use language control flow; native callbacks have a restricted pure numeric body."},
        {"compile_info","Inspect native compilation and structural cache reuse.","display(compile_info());","Reports requested/effective job limits, prepared translation_units, actual compiler_attempts, cache_hits, failed_preparations, peak_compiler_jobs and compilation_seconds. Peak compiler jobs is measured from overlapping compiler intervals. tic/toc excludes their union in wall time. Unchanged bodies, parameter-only edits and comment-only edits reuse cached libraries."},
        {"native","Compile a pure numerical callback to cached native code.","native function real objective(real x){return (x-2)*(x-2);}","Typed solver callbacks compile automatically. Scripts and worksheets link native callbacks and ODE kernels into one library per document. An edited definition recompiles its own object and reuses the unchanged objects. Structure, toolchain and ABI identify the cache. Runtime parameters and solver settings reuse the compiled code. Multiple required translation units may compile concurrently within a bounded GCC job budget."},
        {"i|j|k|ell|basis","Canonical imaginary basis elements.","pentarnion p=1+i-j+0.5*k+ell;","The five real coordinates are ordered (1,i,j,k,ell). Basis products use normalized A_gamma_v1 rules. Preserve explicit parentheses for nonassociative products; the compiler diagnoses ambiguous multiplication chains."},
        {"pent|scalar|pure","Construct a Pentarnion or select its scalar/pure part.","pentarnion p=pent([1,2,3,4,5]); display(scalar(p),pure(p));","pent takes five real coefficients in (1,i,j,k,ell) order. scalar returns the scalar coefficient; pure removes that coefficient. coeff(p,n) selects component0..4."},
        {"realpart|imagpart|arg","Inspect an explicit complex scalar.","complex z=complex(1,2); display(realpart(z),imagpart(z),arg(z));","These operate on explicit complex values, keeping their imaginary part separate from the Pentarnion basis i. arg is the complex phase in radians."},
        {"import|as","Import saved source functions.",R"(import "helpers.p" as science;)","Imports resolve against source/project locations and preserve exact saved source dependencies. Module aliases avoid collisions. Import cycles and source budgets are checked."},
        {"options|with_options|get_option","Create and update named options.",R"(record cfg=options(method="bdf",rtol=1e-8); real r=get_option(cfg,"rtol");)","Pass options records as the final argument where documented. with_options(defaults,name=value,...) overrides known defaults with type checks. Unknown solver options are diagnosed."},
        {"indexing|end|range|linspace","Select entries or construct sample coordinates.","A(1:end); A(:,2); A(1:2:9); vector t=linspace(0,1,101);","Indexing is one-based, with column-major linear indices. end means the last index of its dimension. a:b and a:step:b are bounded real ranges; indexed writes cannot resize an array."},
        {"zeros|ones|eye|size|numel|length","Construct arrays and inspect shapes.","matrix Z=zeros(3,4); matrix I=eye(3); display(size(Z),numel(Z));","zeros/ones allocate real arrays; eye builds a real identity. Shape, element and retained-coordinate limits apply before allocation."},
        {"rand|randn|randi|rng","Generate reproducible random values.","integer seed=rng(\"shuffle\"); matrix U=rand(3,4); rng(seed);","rand is uniform, randn normal, randi bounded integer-valued. rng(\"shuffle\") chooses and returns a seed. Save that seed and pass it to rng to replay the sequence. A cancelled request restores its prior random/workspace snapshot."},
        {"reshape|diag|transpose","Reshape arrays or select diagonal/transpose operations.","matrix B=reshape(A,2,[]); matrix D=diag([1,2,3]); matrix T=transpose(A);","Reshape preserves column-major indexing order and permits one inferred dimension. Transpose does not reverse the order inside Pentarnion products."},
        {"find|logical|meshgrid|ndgrid","Logical masks and coordinate grids.","matrix indices=find(A>0); logicalmatrix mask=logical(A);","find returns one-based selected indices. meshgrid/ndgrid return coordinate arrays through typed multiple outputs. Masks and grids remain bounded real arrays."},
        {"sum|mean|min|max","Reduce or compare real/Pentarnion arrays.","sum(A); mean(A,2); min(A,B); max(A,[],1);","Reductions use the first nonsingleton dimension unless selected. min/max require real orderable entries. Ordered Pentarnion sums retain the defined accumulation order. Per-call threads options may bound native work."},
        {"sin|cos|tan|cot|sec|csc|asin|acos|atan|acot|asec|acsc","Trigonometric functions and their principal inverses.",R"(real angle=atan(1); complex z=sin(complex(0,1)); pentarnion p=tan(0.2+i/2);)","Input angles are in radians. Accepts real, complex, Pentarnion and Hamilton quaternion values. For Pentarnions and Hamilton quaternions, one-element calculus uses the complex slice generated by the argument. Unsupported algebras, poles and invalid real domains produce diagnostics."},
        {"sinh|cosh|tanh|coth|sech|csch|asinh|acosh|atanh|acoth|asech|acsch","Hyperbolic functions and their principal inverses.","pentarnion p=tanh(0.2+i/2);","Accepts real, complex, Pentarnion and Hamilton quaternion values. A pure-real Pentarnion or quaternion cannot select a nonreal result direction. Poles and invalid real domains produce diagnostics."},
        {"exp|expm1|log|ln|log10|log2|log1p|sqrt|cbrt|abs|sign|floor|ceil|round|fix|trunc|atan2|hypot","Elementary numerical functions.",R"(real y=log1p(0.01); complex z=sqrt(complex(-4,0)); real d=hypot(3,4);)","Complex functions use principal branches. abs gives real magnitude. Rounding on complex inputs applies to each coordinate. atan2 and hypot take two real inputs. The legacy whole-algebra exponential is available where previously supported."},
        {"coeff|conj|norm2|abs|inv|associator|commutator","Inspect and operate on algebra values.","real a=coeff(p,0); pentarnion c=conj(p); display(associator(p,q,r));","coeff uses canonical component indices 0..4. Scalar inv retains the algebra reciprocal. Real matrix inv is a native linear-algebra operation; Pentarnion matrix inverses require an explicitly selected left/right real operator."},
        {"dot|norm|axpy","Vector contractions and norms.",R"(real n=norm(A,"fro"); vector z=axpy(2,x,y);)","Use the documented real-coordinate norm conventions. Algebra-valued products preserve order; numeric thread options are maxima, not promises of multiple workers for small arrays."},
        {"threads|parallel_info","Control the coordinated CPU budget.","threads(0); threads(4); display(parallel_info());","0 selects automatic; 1..64 sets a maximum. options(threads=n) controls one call without changing the session. Nested numerical workers receive one inner slot. Actual host workers and configured backend limits are reported separately."},
        {"gaussian_rational","Construct a complex number with exact rational coordinates.","gaussian_rational z=gaussian_rational(\"(1+I)/3\");","Use exact source text or two rational coordinates. Arithmetic, integer powers, realpart, imagpart, conj and equality stay exact. tensor<gaussian_rational,...> supports contractions, Hermitian covariance and even radial moments."},
        {"tensor_weighted_reduce","Compute a weighted precision tensor mean or population variance.","tensor V=tensor_weighted_reduce(T,W,\"variance\",1);","Use a rank-one exact rational or integer weight tensor with nonnegative entries and positive total mass. Weight order follows the selected axes in column-major order. Complex values use squared distance to the weighted mean for variance."},
        {"tensor_quantile","Compute a precision tensor quantile along selected axes.","tensor Q=tensor_quantile(T,rational(\"1/4\"),1);","Use a real precision tensor and an exact rational probability in the unit interval. Each group uses linear interpolation at zero-based rank (n-1)p. tensor_reduce also supports real min, max, range and median."},
        {"tensor_moment","Compute a population central moment along precision tensor axes.","tensor M3=tensor_moment(T,3,[1,3]);","Use an integer order from 2 through 8 and one-based axes. The remaining axes keep their order. Big integer and rational inputs give exact rational moments. mpreal inputs retain working precision and rounding. mpcomplex inputs support even radial moments and return mpreal values."},
        {"tensor_symmetry","Project a precision tensor onto symmetric or alternating entries on an axis pair.","tensor S=tensor_symmetry(T,[1,3],\"symmetric\");","Select two distinct one-based axes of equal extent. The shape stays the same. Integer and rational inputs give exact rational output. Point inputs use the inherited precision. Swapping the axes of the alternating result changes its sign. Complex entries are transposed without conjugation."},
        {"tensor_covariance","Compute covariance across columns of a precision tensor.","tensor C=tensor_covariance(T,\"population\");","Rows are observations and columns are variables. The default sample covariance divides by n-1 and needs at least two rows. Population covariance divides by n. Exact entries give rational covariances. Complex entries give a Hermitian matrix using the inherited point precision."},
        {"tensor_reduce","Sum, average or measure variation over precision tensor axes.","tensor spread=tensor_reduce(T,\"sample_variance\",[1,3]);","Use a one-based axis or a vector of distinct axes. The result keeps the other axes in order, or shape [1] when all axes are reduced. Variance divides by the group size; sample_variance divides by size minus one and requires at least two entries. Exact cells yield rationals, and complex point cells give real squared-magnitude variance."},
        {"tensor_contract","Contract paired axes of dedicated precision tensors.","tensor C=tensor_contract(A,B,2,1);","Use one-based axes of equal extent, or vectors of paired axes. The result keeps the uncontracted axes from A then B, each in original order. A complete contraction uses a rank-one tensor of length one. bigint/rational calculations are exact, and point cells use the inherited MPFR/MPC policy."},
        {"matmul|batchmul","Multiply arrays with ordered native products.","matrix C=matmul(A,B,options(threads=4)); matrix D=A*B;","Real products use native tiles/BLAS; Pentarnion products preserve binary operand order and increasing inner-index accumulation. batchmul accepts tuples of compatible matrix pairs, with uniform batches using packed native dispatch. matmul also contracts compatible rank-two dedicated precision tensors without binary64 conversion."},
        {"pde_discretize|pde_krylov_reduce","Lower exact diffusion coefficients and reduce the sparse model while preserving dissipation.",
            R"HELP(syms x real;
record model=pde_discretize(x,linspace(0,1,1025),options(diffusion=1+x^2,source=x));
record reduced=pde_krylov_reduce(model,model.load,4,options(preserve_mean=1));
display(reduced.stiffness);)HELP",
            "Use conservative nonuniform 1D cells and exact scalar coefficient polynomials. Each end accepts homogeneous Dirichlet, Neumann or Robin data. Shifted sparse Krylov projection preserves discrete dissipation and collocated ports. See docs/sparse-pde-krylov.md."},
        {"galerkin_reduce","Project a linear model with an SPD metric and optional affine constraints.",
            R"HELP(record r=galerkin_reduce(A,B,C,V,options(metric=M,state_scales=scales,
    constraints=G,constraint_values=g,anchor=x0,forcing=f));)HELP",
            "Supply a trial basis in scaled coordinates. Studio checks the affine constraint on the anchor, basis and full vector field, then returns physical lift and projection maps and reduced operators. See docs/constrained-galerkin-reduction.md."},
        {"balanced_truncation","Reduce a small stable continuous-time real linear system.",R"HELP(record r=balanced_truncation([-1,0;0,-5],eye(2),eye(2),1);
display(r.hankel_values);)HELP","Accepts real A, B, C and a retained rank. Returns reduced matrices and projection/lift, Hankel singular values, residuals and an error-bound estimate using computed singular values. The numerical path checks stability, Gramian definiteness and the truncation gap."}
        ,{"certify_linear_flow","Certify state enclosures for a real linear or affine flow.",R"HELP(symbolic_matrix A=symexactmatrix("[0,1;0,0]");
record box=symadvanced("certify_linear_flow",A,options(initial=symexactmatrix("[0;1]"),time="1/2"));
mathdisplay(box.value);)HELP","Supply an exact rational state column or rows of exact initial bounds. Time may be one rational or two bounds. Optional forcing supplies a constant rational column. The optional FLINT backend returns certified bounds for the full supplied domain."}
        ,{"search_diagonal_lyapunov","Search a finite family of exact diagonal quadratic Lyapunov certificates.",R"HELP(syms x real;
record proof=sympoly("search_diagonal_lyapunov",-x+x^3,x,options(weights=symexactmatrix("[1/2;1]"),equilibrium=0,lower=symexact("-1/2"),upper=symexact("1/2"),level="1/8",positive_margin=1,decrease_margin="3/2"));
display(proof.outcome,proof.candidates_tested);)HELP","Weight rows specify candidate diagonal quadratics around the declared equilibrium. The search checks positive even monomials and greedy pairings with symmetric box generators. The regional verifier checks the exact identities before reporting a certificate. An exhausted search leaves stability unresolved."}
        ,{"linear_state_space","Check exact controllability, observability, Gramians and frequency response.","record fit=symadvanced(\"linear_state_space\",A,B,C,options(feedthrough=D,frequency=1));","Checks exact ranks of a small rational continuous-time system. Gramians require a Hurwitz state matrix. A rational frequency returns real and imaginary response matrices when the resolvent is invertible."}
        ,{"verify_affine_sdp","Verify exact bounds or a zero-gap optimum for a supplied affine SDP.","record fit=symadvanced(\"verify_affine_sdp\",stack,c,options(primal=x,dual=Z));","Uses exact principal minors for PSD, rational affine residuals and exact matrix complementarity. Supply a primal witness, a dual witness or both."}
        ,{"strict_convex_qp","Certify the minimum of a small rational strictly convex quadratic program.","record fit=symadvanced(\"strict_convex_qp\",Q,c,options(inequalities=G,bounds=h));","Use a positive-definite Hessian and up to eight linear inequalities. The verified optimum includes exact multipliers, slacks and stationarity evidence."}
        ,{"sylvester","Solve a small exact rational Sylvester matrix equation.","record fit=symadvanced(\"sylvester\",A,B,C);","Checks A*X+X*B=C exactly. Reports a unique solution, an affine family with verified homogeneous directions, or an explicit incompatibility witness."}
        ,{"verify_continuous_riccati","Check an exact continuous-time algebraic Riccati candidate.","record fit=symadvanced(\"verify_continuous_riccati\",A,B,options(weight=Q,control_weight=R,candidate=P));","Checks the rational residual, gain and closed-loop stability of the supplied candidate. The positive-definite Lyapunov certificate is returned when the closed loop is Hurwitz."}
        ,{"restrict_affine_flow","Derive the exact polynomial ODE on a supplied affine chart.","record result=sympoly(\"restrict_affine_flow\",F,X,options(coordinates=U,embedding=B,offset=b,projection=C));","Checks the chart's left inverse and the ambient tangency identity. The result returns the reduced field and both coordinate maps, or an exact normal residual if the field crosses the chart."}
        ,{"verify_lie_symmetry","Check an exact time-dependent point generator for an ODE.","record fit=sympoly(\"verify_lie_symmetry\",F,X,options(time=t,generator=Xi,time_component=tau));","Checks both the prolongation and evolutionary determining equations. Returns the exact residual and characteristic with the source restrictions."}
        ,{"exclude_periodic_lyapunov","Exclude nonstationary periodic orbits from a real polynomial flow.",R"HELP(syms x y real;
record proof=sympoly("exclude_periodic_lyapunov",[y;-x-y],[x;y],options(observable=(x^2+y^2)/2));
display(proof.orbit_excluded);)HELP","Verify weak monotonicity and show that every trajectory with zero drift is stationary. The sign is checked from even monomials or supplied weighted squares. Optional lower and upper bounds restrict the proof to a closed box. See docs/exact-periodic-lyapunov-exclusion.md."}
        ,{"verify_regional_lyapunov","Check an exact regional Lyapunov witness for a real polynomial flow.",R"HELP(syms x real;
record result=sympoly("verify_regional_lyapunov",-x+x^3,x,options(candidate=x^2,equilibrium=0,lower=symexact("-1/2"),upper=symexact("1/2"),level="1/8",positive_margin=1,decrease_margin="3/2",decrease_squares=[2,1,x]));
display(result.outcome);)HELP","Supply F, X, a polynomial candidate, an interior equilibrium, box bounds, a positive level and positive margins. Optional square rows are [positive rational weight, index, polynomial]. Index zero uses 1, and index i uses the box generator (x_i-lower_i)(upper_i-x_i). The verifier checks both exact polynomial identities, normalization, equilibrium, and separation from the box boundary. It returns an invariant attracting sublevel when every premise passes."}
        ,{"certify_periodic_curve","Certify a given periodic curve in a polynomial ODE with 3 to 6 states.",R"HELP(syms x y z real;
record orbit=sympoly("certify_periodic_curve",[-y;x;-4*x*y],[x;y;z],options(graph=x^2-y^2));)HELP","Checks ambient tangency by exact polynomial division, bounds the period with Arb, and can certify transverse attraction or repulsion. The two graph variables denote normalized circle coordinates. See specs/certified_periodic_curve_v0_2.txt."}
        ,{"classify_affine_linear_orbits","Classify all periodic trajectories of a rational affine-linear field.",R"HELP(syms x y u v real;
record families=sympoly("classify_affine_linear_orbits",[-y;x-1;-2*v;2*u],[x;y;u;v]);
display(families.frequency_count,families.periodic_support_count);)HELP",
            "Checks affine equilibria, exact imaginary-frequency eigenspaces, resonances and least periods without a period or state search box. The proof report gives exact algebraic frequency descriptions and every periodic support. See docs/exact-affine-linear-periodic-orbits.md."}
        ,{"classify_radial_orbits","Classify all periodic orbits of a radial polynomial field or a verified polynomial conjugate.",R"HELP(syms x y z real;
record family=sympoly("classify_radial_orbits",[-y;x;-z+x^2-y^2-4*x*y],[x;y;z]);
display(family.orbit_count,family.period_over_pi);)HELP",
            "The first two equations have polynomial radial drift and angular rate. The remaining equations have a radial matrix lift with verified hyperbolicity and polynomial forcing. The report separates stationary radii, lists rigorous least-period bounds divided by pi, and gives the original-coordinate graph when it fits the symbolic budget. Supply options(chart=C,inverse=I) for a verified polynomial change of coordinates. See docs/exact-global-radial-orbits.md."}
        ,{"scan_spatial_orbits","Search a bounded real region using automatically generated coordinate sections.",
            R"HELP(syms x y z real;
record scan=sympoly("scan_spatial_orbits",[-x;-2*y;-3*z],[x;y;z],
    options(lower=[-1;-1;-1],upper=[1;1;1],period=symexactmatrix("[1/10;10]")));)HELP",
            "Uses exact rational region and period bounds for three to six states. Optional lyapunov=V can exclude contained cycles by an exact polynomial certificate. Classified region leaves and generated sections determine return coverage. Certified returns retain least-period, containment and same-orbit evidence when proved. See docs/automatic-regional-spatial-orbits.md."}
        ,{"search_spatial_orbits","Search a bounded affine section and period interval for transverse spatial orbits.",
          "sympoly(\"search_spatial_orbits\", F, X, options(section=N, offset=C, lower=L, upper=U))",
          "Returns certified section returns, excluded boxes and unresolved boxes. A separate proof checks whether each return period is the least period. See specs/spatial_orbit_search_v0_2.txt."}
        ,{"discover_spatial_orbit","Discover and certify a spatial periodic orbit near a transverse section and period seed.",
          "sympoly(\"discover_spatial_orbit\", F, X, options(section=N, offset=C, lower=L, upper=U))",
          "Supply 3 to 6 exact real states. Bounds contain the free section coordinates followed by the period. Validated multiple shooting proves a nonstationary orbit and local uniqueness in the shooting box. Set least_period=1 to request a separate least-period proof. See specs/validated_spatial_orbit_discovery_v0_2.txt."}
        ,{"discover_periodic_orbit","Discover a planar periodic orbit from a section bracket.",R"HELP(syms x y real;
symbolic g=1-x^2-y^2+(x^2-y^2)/2;
record result=sympoly("discover_periodic_orbit",[x*g-y;y*g+x],[x;y],options(inner_radius="11/10",outer_radius="6/5"));)HELP","Validates a full angular return map and its endpoint displacement signs, then encloses the discovered crossing and minimal period. See specs/validated_periodic_orbit_discovery_v0_2.txt."}
        ,{"certify_periodic_orbit","Certify a periodic orbit of an exact planar rational ODE.",R"HELP(syms x y real;
symbolic radial=1-x^2-y^2;
record orbit=sympoly("certify_periodic_orbit",[x*radial-y;y*radial+x],[x;y],
    options(inner_radius="9/10",outer_radius="11/10"));
display(orbit.outcome);)HELP","Arb checks the exact source domain, positive rotation speed in the chosen direction, and strict inward signs on both circles. The return map then gives existence and a period enclosure. A divergence certificate adds uniqueness and hyperbolicity. Backward checking can certify a repeller. Read orbit_exists before using the proof or period. See specs/certified_periodic_orbit_v0_2.txt."}
        ,{"certify_trapping_region","Prove a rectangle is forward invariant for an exact real rational ODE.",R"HELP(syms x y real;
record result=sympoly("certify_trapping_region",[-x+y/8;-y+x/8],[x;y],options(lower=symexact([-1;-1]),upper=symexact([1;1])));
display(result.outcome);)HELP","Checks the rational source over the entire box and the inward normal speed on each face. With FLINT Arb, all strict face signs prove forward invariance and a verified outward sign gives a counterexample. Tangencies and insufficient coverage remain unresolved. See specs/certified_trapping_region_v0_2.txt."}
        ,{"certify_nonlinear_flow","Enclose a real rational nonlinear flow with verified time slabs.",R"HELP(syms x real;
record flow=sympoly("certify_nonlinear_flow",x^2,x,options(initial=1,time="1/2"));
mathdisplay(flow.value);)HELP","Supports one to four exact real rational field components. Initial data may be a column of exact values or a matrix with one lower and upper bound per row. With non_autonomous=1 the last variable is time. State bounds at the requested time are available only when all slabs are certified. A stopped run reports the certified prefix and its termination reason."}
        ,{"certify_improper_integral","Certify a rational integral to positive infinity.",R"HELP(syms x real;
record integral=sympoly("certify_improper_integral",1/(1+x^2),x,options(lower=0,panels=512));
mathdisplay(integral.value);)HELP","Checks the complete half-line for source poles, proves rational tail convergence or divergence, and uses Arb on an exact compactification."}
        ,{"certify_exponential_integral","Certify a rational half-line integral with a positive exponential decay rate.",
            "record area=sympoly(\"certify_exponential_integral\",1+x^2,x,options(lower=0,rate=2));",
            "Uses exact polynomial growth and exponential moments for the tail, with Arb bounds for the finite panel range. Inspect outcome and tail_bound."}
        ,{"certify_weighted_improper_integral","Certify integrals with rational endpoint powers and rational bodies.",
            "record area=sympoly(\"certify_weighted_improper_integral\",1,x,options(lower=0,upper=1,lower_exponent=\"-1/2\"));",
            "Endpoint valuations include rational zeros and poles. Uses exact power substitutions and the optional FLINT Arb adapter. Omit upper for a positive half-line."}
        ,{"search_dynamics_sos","Search jointly for exact polynomial Lyapunov and trapping certificates.",
            "record proof=sympoly(\"search_dynamics_sos\",F,[x;y],options(radius=\"1/2\"));",
            "Finds Lyapunov and decay Gram matrices and verifies the original Lie derivative identity. Radius adds a ball multiplier and a certified trapping sublevel. Failed searches remain unresolved."}
        ,{"search_affine_sdp|search_sos","Search for exactly verified conic and sum-of-squares certificates.",
            "record proof=sympoly(\"search_sos\",x^4+x^2*y^2+y^4+1,[x;y]);",
            "Numerical projections propose rational matrices. Exact PSD and affine or polynomial identities verify accepted certificates. An unresolved search does not prove nonexistence."}
        ,{"certify_integral","Certify a proper real integral on a finite interval.",R"HELP(syms x real;
record area=sympoly("certify_integral",x^2,x,options(lower=0,upper=1,panels=128));
mathdisplay(area.value);)HELP","The optional FLINT Arb adapter checks original domain conditions on every panel and bounds the definite integral. Specify an exact positive tolerance to check the enclosure width. A pole or unresolved domain produces an inconclusive report."}
        ,{"pod","Compute a proper orthogonal decomposition of real snapshots.",R"HELP(matrix X=[13,7,10,10;-4,-4,-3,-5;2,2,2,2];
record reduced=pod(X,1,options(center=1));
display(reduced.retained_energy_fraction,reduced.discarded_frobenius);)HELP","Rows are state coordinates and columns are snapshots. Set center=0 to project about zero; otherwise subtract each row mean. The retained rank can be zero. Basis columns and their coordinates reconstruct the snapshots by adding the stored mean. Reports include captured energy, discarded-singular-value and measured errors, and a degeneracy flag at a repeated spectral cutoff. Supports at most 512 rows or columns and 100000 input entries."},
        {"det|lu|qr|chol|svd|eig|schur|rank|rcond|cond","Real dense linear algebra.","real d=det(A); record factors=svd(A); record e=eig(A);","LU uses P*A=L*U; pivoted QR uses A*P=Q*R; SVD uses A=U*S*V'. Complex eigendata is split into real/imaginary arrays. Whole-Pentarnion matrix determinant/inverse identities are not assumed."},
        {"linsolve|solve_report","Solve real linear equations or least-squares systems.",R"(matrix x=linsolve(A,b,options(method="qr")); record r=solve_report(A,b);)","Methods: lu, qr, cholesky, svd, subject to shape/rank requirements. Inspect residuals, conditioning and converged fields. A least-squares candidate need not solve an inconsistent equation exactly."},
        {"leftop|rightop|solveleft|solveright","Explicit Pentarnion left/right real-coordinate equations.","matrix L=leftop(A); matrix X=solveleft(A,B); matrix Y=solveright(A,B);","solveleft solves A*X=B; solveright solves X*A=B. Each Pentarnion contributes five ordered real coordinates. det(leftop(A)) describes that real operator; it does not define an associative algebra matrix determinant."},
        {"sparse|full|nnz|sparsemul|sparsetranspose|sparsesolve|sparse_solve_report","Sparse CSC storage and native sparse solves.","record S=sparse(A); matrix x=sparsesolve(S,b);","Canonical one-based CSC assembly combines duplicate entries and removes exact zeros. Products support real/Pentarnion data; native SparseLU/BiCGSTAB solves require real coordinate operators. Unavailable rank/condition estimates are explicitly marked."},
        {"jacobian|gradient|hessian|jvp|vjp|hvp|derivative_check","Native first/second derivatives and derivative products.","matrix H=hessian(objective,[1,2]); matrix v=hvp(objective,[1,2],[1,0]);","AD is analytic/default; finite_difference is explicit. Hessian/HVP require one real objective; HVP avoids constructing a full Hessian. ODE RHS state/parameter/time partials are distinct from integrated trajectory sensitivities. gradient also supports sampled data."},
        {"root|rootsolve|fixedpoint|equilibrium","Native scalar roots, square systems and equilibria.","record r=root(f,[0,2]); record q=rootsolve(F,[1,1]);","root uses bracketed TOMS748; rootsolve uses KINSOL newton/line_search. Native generated Jacobians or explicit finite differences apply. Always inspect converged/status/residual_norm; solver_failed with residual 1 in root-finding is the deliberate x*x+1 no-real-root example."},
        {"lsqfit|lsqnonlin|curvefit|odefit","Fit nonlinear real-coordinate residuals with Ceres.","record fit=lsqfit(residuals,initial,options(method=\"lm\")); curvefit(model,p0,xdata,ydata,options(...)); odefit(model,initial,times,observations,options(...));","Methods lm/dogleg; losses none/huber/soft_l1/cauchy. Options include lower/upper, parameter_scale, weights, parameters, max_iterations/max_evaluations/max_wall_seconds, starts/multistart/seed and explicit covariance. Callbacks compile to cached DLL/SO code; Pentarnion values flatten to five ordered real coefficients. ODE fitting uses CVODES trajectory sensitivities. Covariance requires stated local-linear/Gaussian assumptions. See examples/inference-and-experiment-design/least-squares."},
        {"minimize","Optimize a native real objective with NLopt.","record result=minimize(objective,initial,options(algorithm=\"lbfgs\"));","Algorithms lbfgs, bobyqa, nelder_mead, slsqp, cobyla, direct, crs2, isres. Global algorithms require finite lower/upper bounds. Nonlinear inequality/equality callbacks require a supported constrained algorithm; inequalities mean c(x)<=0. All objective/constraint bodies are compiled native code. Inspect converged, feasible, constraint_violation, status and history. Set seed and evaluation/time budgets explicitly. Finite global searches do not certify a global optimum. See examples/optimization-and-control/optimization."},
        {"ode|odesolve|solution","Declare and solve an ODE with cached native RHS/Jacobian.",R"(ode decay(t,real y;real a){y'=-a*y;} solution s=odesolve(decay,y=1.0,a=2.0,t0=0,t1=5,method="bdf");)","Methods bdf/adams/erk/esdirk; jacobian analytic(default) or finite_difference. Access s.t and named states. Parameters, initials, tolerances and time bounds do not change the structural compilation cache. Advanced events/sensitivity controls are documented in advanced-odes."},
        {"odeevents|odesens|odestats|odewindow|odeadjoint","Advanced ODE events, sensitivity analysis and statistics.","record events=odeevents(s); matrix sens=odesens(s); record stats=odestats(s);","Native event callbacks support directed/terminal roots. CVODES integrates forward parameter/initial sensitivities and checkpointed terminal-objective adjoints. Dense evaluation uses retained integrator polynomials when available. Inspect method and combination restrictions. See examples/ordinary-differential-equations/advanced-odes."},
        {"mapiterate|mapdiagram|returnmap","Native discrete map orbits and sampled orbit diagrams.","record orbit=mapiterate(map,initial,options(iterations=100));","Compiled maps preserve bracketing and reuse structure across parameter changes. Options control transients, stride, escape/work limits. mapdiagram resets the initial state for each parameter value; it is a sampled orbit diagram, not branch continuation or proof of chaos. See examples/dynamics-and-bifurcations/discrete-maps."},
        {"interp1","One-dimensional interpolation of real or algebra-valued samples.",R"(matrix yq=interp1(x,y,xq,"pchip","clamp");)","Call interp1(x,values,queries[,method[,boundary]]). Use finite, strictly monotone knots (increasing or decreasing) and one observation per knot. The default is linear interpolation with an error outside the domain. Methods include nearest, spline (not-a-knot), natural, periodic, pchip, akima and makima. Boundary policies include error, clamp, extrap and periodic for a periodic spline. Periodic cubic needs matching endpoint values and wraps by default. Scalars and matrices of queries preserve their shape and the sample algebra. See docs/interpolation.md."},
        {"interp2","Interpolate samples on a two-dimensional rectangular grid.",R"(matrix v=interp2([0,1],[0,2],[0,1;2,3],[0.25,0.75],1);)","Call interp2(x,y,values,xq,yq[,method[,boundary]]). Use a grid matrix of Ny rows and Nx columns or a flattened vector with x fastest. Axes may increase or decrease strictly. Query coordinates are paired with equal shapes or scalar broadcasting. Default interpolation is multilinear. Nearest and separable cubic methods are supported, preserving the algebra of the sample values. See interp1 for methods and boundary policies."},
        {"interp3","Interpolate samples on a three-dimensional Cartesian grid.",R"(real v=interp3([0,1],[0,1],[0,1],[0,1,2,3,4,5,6,7],0.2,0.3,0.4);)","Call interp3(x,y,z,values,xq,yq,zq[,method[,boundary]]). Sample vectors use x fastest, then y and z. A (Ny*Nz) by Nx matrix or a typed tensor with axis-order dimensions can also supply samples. Queries are paired or scalar-broadcast. Methods and boundary policies follow interp1."},
        {"interpnd","Interpolate a sampled field on a Cartesian product of coordinate axes.",R"(matrix q=interpnd((x,y,z),values,[0.2,0.3,0.4;0,0,0]);)","Call interpnd((axis1,axis2,...),values,queries[,method[,boundary]]). Use two to sixteen strictly monotone axes. The sample order has the first axis fastest. Accept a flattened vector or typed tensor and a real query matrix with one point per row. Return a column of sample values. Default interpolation is multilinear, and nearest and separable cubic are supported. Cubic Hermite methods with nonlinear slope selection can depend on the axis order."},
        {"scatteredinterp","Interpolate or approximate irregularly spaced samples.",R"(matrix q=scatteredinterp(sites,values,queries,"idw",options(power=2));)","Call scatteredinterp(points,values,queries[,method[,boundary]][,options(...)]) with points and queries as real matrices, one site per row. Methods are nearest (default), Delaunay linear (2D/3D), idw with positive power, and Gaussian rbf with positive shape and nonnegative smoothing (up to 512 sites). Linear needs a full-dimensional sample cloud of up to 4096 sites and defaults to an error outside the convex hull; boundary nearest selects nearest-neighbour fallback. RBF with zero smoothing interpolates samples; positive smoothing regularizes. Results are a column, retaining the sample algebra."},
        {"deval","Evaluate a stored ODE solution between output times.","matrix p=deval(s,queries);","New ODE solutions retain native integrator dense polynomials when enabled; legacy sampled solutions use their documented sample/RHS Hermite path. Queries must lie inside the solved interval."},
        {"trapz|cumtrapz|diff|divergence|laplacian|integral","Numerical calculus on samples or functions.","real area=trapz(x,y); real a=integral(f,0,1);","Sampled differences/gradients obey spacing and shape checks. A nonempty second derivative/laplacian requires at least three samples along every differentiated axis. Generic integral currently uses the existing supported callback contract. Native optimizer/ODE/map callbacks are separate compiled interfaces."},
        {"figure|close|clf|dock|undock|tilefigures","Create, name, arrange and clear figures.",R"(figure(1,"Name","Results","NumberTitle","off"); tilefigures("studio",1,2);)","Figures can be docked in Studio or undocked and tiled on the desktop. close(\"all\") closes figures. Save whole figures or individual subplots as PNG/JPEG/SVG through their controls."},
        {"subplot|plot|plot2|plot3","Plot real samples or projected Pentarnion vectors/trajectories.",R"(subplot(2,1,1); plot(t,y); plot3("i","j","k",p,q);)","plot handles component time series/real coordinates; plot2/plot3 select canonical component axes for Pentarnion vectors or trajectories. Arrows distinguish vectors. Each subplot supports zoom, pan, reset, sample markers, multiple removable data tips and export."},
        {"title|xlabel|ylabel|zlabel|caption","Annotate the current subplot.",R"(title("Trajectory"); xlabel("$t$"); caption("$p(t)$");)","Supported LaTeX math is rendered natively. Annotation strings belong to the active figure/subplot and are included in image/SVG exports."},
        {"save|load","Save or restore workspace data.",R"(save("workspace.pws","A","p"); load("workspace.pws");)","Paths resolve relative to the source/project data directory. Console load introduces saved names; scripts declare typed targets before load. Workspace files contain data, not arbitrary executable filesystem commands."},
        {"readmatrix|writematrix|csvread|csvwrite|xlsread|xlswrite","Read and write numeric CSV/XLSX data.",R"(matrix A=readmatrix("data.csv"); writematrix(A,"results.xlsx");)","CSV uses native parsing; XLSX uses xlsxio. Optional sheet names apply to XLSX. Only the documented numeric table formats are accepted; this is not an Excel automation interface."},
        {"assert|error|warning","Report conditions, errors and warnings.",R"(assert(x>0,"positive x required"); warning("check convergence");)","error and failed assertions stop the request. Warnings print in red without stopping it. Ordinary output stays black. Click a source diagnostic to navigate to its line."},
        {"ctrl+c|interrupt","Cancel a run or abandon an unfinished command.","Press Ctrl+C in Studio.","While idle, Ctrl+C copies selected text or abandons an unfinished command. During a calculation or an input prompt, Ctrl+C requests cancellation. A native call may finish its documented cancellation unit first."}
        ,{"lyapunov|stability|poincare|recurrence","Analyze native ODE/map dynamics.",R"(record L=lyapunov(model,initial,options(t1=50,qr_step=.5));)","Generated tangent equations and real QR give finite-time spectra; transient/time/QR refinement is required. Poincare uses localized native event data. Stability checks residuals and real-coordinate eigenvalues. Finite estimates do not certify chaos. See examples/dynamics-and-bifurcations/chaos-analysis and specs/chaos_v0_2.txt."}
        ,{"ensemble","Evaluate independent cached native map experiments.",R"(record E=ensemble(map,initial_rows,options(iterations=100,threads=4));)","Rows are independent real-coordinate initial states. Shared workers, deterministic task identities and separate failed/escaped statuses preserve native body reuse. This is a bounded map ensemble, not general parfor or ODE ensembles. See examples/parallel-computing/parallel-map-ensembles."}
        ,{"pdesolve|pdecoeff","Solve one-dimensional real/Pentarnion reaction-diffusion equations.",R"(record u=pdesolve(reaction,x,u0,options(method="fd",boundary="periodic",diffusion=.1,t1=1,time_step=.001));)","Reaction signature (state,real time,real space[,fixed parameters]) is compiled/cached. fd uses uniform centered differences; fem uses P1 consistent mass and a nodal-interpolant reaction load. Periodic, constant Dirichlet and zero-flux Neumann boundaries; checked explicit RK4 limits. All five coefficients retained. pdecoeff(u,0..4) selects a real field. See examples/pdes-and-finite-elements/pdes-and-geometry and PDE_GEOMETRY_GUIDE.txt."}
        ,{"surf|imagesc|contour|isosurface|curvegeometry","Plot real scalar fields and inspect sampled real curves.",R"(imagesc(x,y,Z); surf(x,y,Z); contour(x,y,Z,[.5,1]); isosurface(x,y,z,V,level);)","Z rows follow y and columns x. Volume samples use x-fastest order, y rows per z slice. Geometry kernels retain physical vertices/scalars; native PNG/JPEG/SVG exports and mesh data tips are supported. curvegeometry returns sampled arc/tangent/normal/curvature estimates. Native chart metrics/geodesics and tagged surface geometry use separate explicit APIs: help chartgeometry; help meshplane."}
        ,{"fft","Compute a discrete Fourier transform.",R"HELP(record F=fft([1,0,0,0,0],5);)HELP","Call fft(x[,nfft_or_options[,axis]]). Arbitrary supported lengths (including primes) use a radix-2 or Bluestein path. The forward is unscaled. Results contain matching real and imag arrays, plus magnitude and phase for ordinary real/complex input. For algebra values the Fourier imaginary unit is external; real and imag retain the same algebra, coordinates and order. See Signal Processing."}
        ,{"ifft","Compute an inverse discrete Fourier transform.",R"HELP(record x=ifft(fft([1,2,3,4]));)HELP","Pass a split real/imag spectrum record. Use optional output length or axis settings consistently. The inverse is normalized by the transformed length and retains both components. Algebra-valued parts are reconstructed coordinatewise."}
        ,{"fft2","Transform both axes of a matrix.",R"HELP(record F=fft2([1,2;3,4]);)HELP","Call fft2(A[,rows,cols]). Each spatial axis is transformed, with optional zero padding or truncation. Returned real and imag matrices retain the input's algebra type and the requested extents. For ordinary real/complex input magnitude and phase are also available. The forward transform is unscaled."}
        ,{"ifft2","Invert a two-dimensional split Fourier transform.",R"HELP(record x=ifft2(fft2([1,2;3,4]));)HELP","Use ifft2(F[,rows,cols]) with a compatible split spectrum record. The result is normalized by the product of transformed extents, with matching real and imaginary matrices."}
        ,{"fftn","Compute a multidimensional Fourier transform.",R"HELP(record F=fftn(tensor([1,2,3,4,5,6,7,8],[2,2,2]));)HELP","Use fftn(A[,shape]) for real or algebra-valued matrices/tensors, or split-complex input. Every axis is transformed with explicit first-axis-fastest sample ordering. Optional shape resizes axes with padding or truncation. Output components preserve the rank and algebra. Forward normalization is unscaled."}
        ,{"ifftn","Invert a multidimensional split Fourier transform.",R"HELP(record x=ifftn(fftn([1,2;3,4]));)HELP","Use ifftn(F[,shape]) with the split real/imag record. Returns both components with matched shape and normalized inverse axes. For algebra-valued arrays each real basis coefficient is transformed independently."}
        ,{"pwelch","Estimate a Welch power spectral density.",R"HELP(record P=pwelch([1,0,1,0,1,0],options(fs=100,segment=4));)HELP","Uses complete overlapping segments, selected window and detrend. Real input defaults to a one-sided density with the appropriate DC/Nyquist normalization; explicit split-complex input uses two-sided density. Supports arbitrary checked FFT lengths. Defaults to Hann window, 50 percent overlap and constant detrending."}
        ,{"autocorr","Calculate a finite-sample autocorrelation sequence.",R"HELP(record r=autocorr([1,2,1,0],options(max_lag=2));)HELP","Use autocorr(x[,options(max_lag=...,demean=1)]). Specify a lag range and mean-removal convention. Returns correlation and lag coordinates for real observations; see specs/science_data_v0_2.txt."}
        ,{"findpeaks","Find local peaks and optional prominence and width properties.",R"HELP(record p=findpeaks([0,1,0,2,0],options(min_prominence=0.5));)HELP","Real sampled values support min_height, min_distance, min_prominence, min_width, max_width, relative_height and fs. Returns values, indices and count plus refined positions, widths and prominence in extended calls. Peak properties depend on finite observation support."}
        ,{"variance|stddev","Compute real-vector variance and standard deviation.","real v=variance(x); real sigma=stddev(x,1);","The default flag 0 uses the sample divisor N-1 and requires at least two observations. Flag 1 uses population divisor N. The variance and the standard deviation must be representable, with separate overflow checks."}
        ,{"covariance","Compute the covariance matrix of real observations.","matrix C=covariance(X); matrix P=covariance(X,1);","Rows are observations and columns are variables. The default sample denominator is N-1; flag 1 selects population normalization. The returned covariance matrix is symmetric."}
        ,{"quantile","Compute real-data quantiles.","matrix q=quantile(x,[.25,.5,.75]);","Use scalar or vector probabilities between 0 and 1 inclusive. The type-7 linear interpolation uses the sorted data at index 1+(N-1)*q. A scalar probability returns a real, and multiple probabilities return a row vector."}
        ,{"histogram","Compute histogram counts, centres and density.","record h=histogram(x,edges); display(h.counts,h.included,h.excluded);","Bins include the left edge and exclude the right edge, except the final bin which includes its upper endpoint. Density uses included observations divided by bin width. Use histplot for native filled bars."}
        ,{"normpdf|normcdf|norminv","Evaluate the normal density, CDF and inverse CDF.","display(normpdf(x,0,1),normcdf(x,0,1),norminv(.95,0,1));","Optional mean and standard deviation default to 0 and 1. Standard deviation must be positive; inverse probabilities are strictly between 0 and 1. Scalar and real matrix inputs retain their shape."}
        ,{"syms|symexact|symelement|symcomponents|symeq|mathdisplay","Declare and display first-class symbolic values.",R"(use_algebra("A_gamma",gamma=1); pentarnion p; mathdisplay(symcomponents(p));)","Use a bare real or complex declaration for a scalar. Select an algebra explicitly for formal algebra elements and declare pentarnion p; or element<A> p;. Numeric literals are exact in symbolic expressions. See specs/symbolic_workflows_v0_2.txt and examples/algebra-and-identities/symbolic-algebra-and-odes."}
        ,{"symode|symjacobian|symcode|symsolve|symresidual","Derive, inspect and solve symbolic component ODEs.","real t; real x; M=symode(-2*x,[x],t); mathdisplay(M); mathdisplay(symjacobian(M));","symcode returns checked ODE source. symsolve(M,[1],options(t1=1)) uses cached native integration and can monitor lowerable domain restrictions with native events. See specs/symbolic_workflows_v0_2.txt."}
        ,{"vpa","Evaluate a real or complex expression at a selected working precision.",R"HELP(mathdisplay(vpa("sqrt(2)",100));)HELP","Set working precision to 2–1000 decimal digits. Pass decimal source as text and use options(x=\"1/3\") for exact input bindings. Use I in closed complex source, for example vpa(\"1+I\",80). Complex evaluation uses the optional GNU MPC backend. Supply nearest_even (default), toward_zero, down, or up as the final string argument. Closed ordinary operators use the highest point precision among their operands. Equally precise points with different rounding policies use nearest_even. Stored binary64 inputs contribute their actual values. Use evalf for explicit binary64 conversion."}
        ,{"mpcomplexodesolve","Integrate a complex symbolic ODE with a real MP clock.",R"HELP(syms z complex;
syms t real;
mpcomplex unit=mpcomplex("I",70);
symbolic_model model=symode(unit*z,z,t);
record flow=mpcomplexodesolve(model,mpcomplex("1+I",70),[0;1/5],options(tensor_outputs=1));
mathdisplay(flow.values);)HELP","Supports one to six complex states, polynomial and rational expressions, conjugation, entire functions and guarded trigonometric quotients, and principal log, log10 and square root off the nonpositive real cut. Set mass to a closed square real or complex matrix for M y'=f. Requested tangents and parameter sensitivities use interleaved real and imaginary coordinates. Pass bound parameter symbols in sensitivity for derivatives along their real directions. The radau7 option selects the seventh-order stiff method."}
        ,{"mpbvpsolve","Solve nonlinear boundary-value problems using MPFR.",
            "record fit=mpbvpsolve(model,initial,knots,options(boundary=F,left_state=L,right_state=R));",
            "Uses MPFR multiple shooting with analytic multipoint derivatives and tighter numerical reintegration. Supports integral accumulator states, fixed-parameter continuation and secant pseudo-arclength through folds."}
        ,{"mpfdesolve|mpfderesume","Solve or continue a common-order Caputo IVP in MPFR.",R"HELP(syms x t real;
symbolic_model model=symode(-x,x,t);
record flow=mpfdesolve(model,1,[0;1/2;1],options(alpha="1/2",steps=32,digits=80,method="pi_trapezoid",retain_checkpoint=1));
record next=mpfderesume(model,flow.checkpoint,options(additional_steps=16));
mathdisplay(next.values);)HELP",
            "Use pece or pi_trapezoid for one fixed lower terminal and common order. Output times do not change the integration history. Compatible continuation keeps accepted MPFR states and RHS history. Alpha=1 uses the existing ordinary MPFR ODE solver. See docs/multiprecision-caputo.md."}
        ,{"mpodesolve","Integrate an explicit or stiff real-coordinate ODE using MPFR. Select method=\"radau\" for stiffness.",R"HELP(syms x t real;
symbolic_model model=symode(-2*x,[x],t);
record flow=mpodesolve(model,1,[0;1/2;1],options(digits=50,tangent=1));
mathdisplay(flow.values);)HELP","Use up to twelve ordered real state coordinates and explicit sample times. Select method radau7 for four-stage, seventh-order Radau IIA, or radau for the existing fifth-order method. Rank-one bigint, rational and mpreal tensors produce mpreal tensor outputs alongside the existing symbolic matrices. Use tensor_outputs=1 to request tensors from ordinary inputs. Write tolerances as exact text. Set mass to a closed square constant matrix or rank-two precision tensor to solve M y'=f. Optional analytic tangents, bound parameter sensitivities and finite-time QR rates use the same precision. Local error control provides numerical evidence."}
        ,{"mpsvd","Compute the economy SVD of a real matrix with multiprecision Jacobi rotations.",R"HELP(record result=mpsvd(symexact([1,2;2,1;0,0]),80);
mathdisplay(result.singular_values); mathdisplay(result.u); mathdisplay(result.v);)HELP","For an m by n matrix, U and V have min(m,n) columns. The singular_values column is nonnegative and descending. The factors satisfy A approximately equal to U times the diagonal singular values times the transpose of V. Singular values at or below the threshold are truncated to zero. The reciprocal condition estimate is the ratio of the smallest to largest retained singular value for full numerical rank and zero otherwise. Inspect outcome and evidence for convergence and guard-precision reconstruction and orthogonality checks. Repeat from exact input with more digits to investigate precision-sensitive rank estimates."}
        ,{"mplstsq","Solve a full-column-rank multiprecision least-squares problem.",R"HELP(record fit=mplstsq(symexactmatrix("[1,0;1,1;1,2]"),symexactmatrix("[1;2;2]"),80);
mathdisplay(fit.value);)HELP","Uses native column-pivoted Householder QR and checks stationarity at guard precision. Supports tall or square real (up to 16 rows) and complex (up to 8 rows) matrices and precision tensors. Complex rank and stationarity diagnostics come from the real block. Rank-deficient or unresolved systems retain diagnostics without a solution."}
        ,{"mpqr","Factor a dense real matrix with multiprecision column-pivoted Householder QR.",R"HELP(record fit=mpqr(symexact([1,0;1,1;0,2]),80);
mathdisplay(fit.q); mathdisplay(fit.r);)HELP","The economy factors satisfy A(:,permutation) approximately equal to Q*R. The one-based permutation is a row vector. The reported rank is a numerical estimate at the requested precision. Reconstruction and orthogonality are measured independently in guard precision."}
        ,{"mpmatrixfun","Evaluate entire matrix functions using multiprecision block exponentials.",R"HELP(record S=mpmatrixfun(symexactmatrix("[1,3;0,1]"),"sin",90);
mathdisplay(S.value);)HELP","Supports real and complex exp, sin, cos, sinh, cosh and phi1 through phi6 at 2 to 220 digits. Use frechet_, second_frechet_ or third_frechet_ with one, two or three matching real or complex directions. The equivalent real block has at most 16 rows. Every returned matrix is checked at two precisions after extracting and combining its blocks. See docs/multiprecision-entire-matrix-functions.md."}
        ,{"mpexpm","Evaluate a matrix exponential at a selected precision.",R"HELP(record E=mpexpm(symexactmatrix("[0,-1;1,0]"),80);
mathdisplay(E.value);)HELP","Accepts real square matrices of order 1 to 6 at 2 to 250 digits or complex matrices of order 1 to 3 at 2 to 220 digits. The complex route uses MPC coordinates and an equivalent real MPFR block exponential. Both routes report numerical precision refinement."}
        ,{"mpeigsym","Find eigenvalues and eigenvectors of a dense real symmetric matrix with MPFR.",R"HELP(symbolic_matrix A=symexactmatrix("[1,1e-60;1e-60,1]");
record spectrum=mpeigsym(A,100);
mathdisplay(spectrum.values);
mathdisplay(spectrum.vectors);)HELP","Accepts closed real symmetric matrices of order 1 to 16 at 2 to 1000 digits. Returns ascending eigenvalues and corresponding vector columns. Inspect outcome and guard-precision eigenpair and orthogonality residuals."}
        ,{"mpsparsecg","Solve a sparse real positive-definite system with multiprecision conjugate gradients.",R"HELP(record fit=mpsparsecg([1,1,2,2],[1,2,1,2],symexact([2,-1,-1,2]),symexact([1;1]),80);
mathdisplay(fit.value);)HELP","Use unique one-based coordinates, both symmetric off-diagonal entries and every positive diagonal. The solver checks row diagonal dominance and one strict row per component. Jacobi is the default preconditioner. Read converged and the independent input_residual_inf before using the solution."}
        ,{"mpsparsegmres|mpoperatorgmres","Solve nonsymmetric sparse and matrix-free linear systems with native MPFR GMRES.",R"HELP(syms x y real;
record solved=mpoperatorgmres([4*x+2*y;x-y],[x;y],symexact([8;-1]),80);
mathdisplay(solved.value);)HELP","Use mpsparsegmres(I,J,V,b,digits,options(...)) for unique one-based sparse coordinates. Use mpoperatorgmres(F,X,b,digits,options(...)) for a checked homogeneous linear expression action. Complex GMRES uses paired real and imaginary coordinates and optional MPC. Matrix-free complex actions can include linear conjugation. Optional restart selects the real Arnoldi dimension. Both routes accept Jacobi. Matrix-free complex actions check the real/imaginary diagonal blocks at two precisions. Residuals are independently recomputed at guard precision."}
        ,{"mplu","Factor a real square matrix with native complete-pivot multiprecision LU.",R"HELP(record fit=mplu(symexact([0,2;3,4]),80);
mathdisplay(fit.l); mathdisplay(fit.u);)HELP","The row and column permutation vectors identify L*U's source ordering. Read factors_valid and the guard-precision input residual. The numerical rank estimate and nonzero pivot count describe the selected working precision, including singular cases."}
        ,{"mplinsolve","Solve real or complex multiprecision linear systems, including typed tensor inputs.",R"HELP(record fit=mplinsolve(symexact([2,1;1,1]),symexact([3;2]),60);
mathdisplay(fit.value);)HELP","The solve reports numerical rank, residual and reciprocal condition estimates at the requested precision. Pass exact source to test near-singular matrices."}
        ,{"ratapprox","Find the closest rational with a bounded denominator.",R"HELP(record fit=ratapprox(0.1,10); mathdisplay(fit.absolute_error);)HELP","Returns exact candidate and input fractions and the exact absolute difference from the supplied value. Accepts exact rational text, a real stored point or an integer. A candidate for a stored point is not evidence of its underlying exact value."}
        ,{"symexactmatrix","Create an exact matrix directly from scalar source text.",R"HELP(symbolic_matrix A=symexactmatrix("[9007199254740993,1/3;0.1,2^512+1]");)HELP","Comma-separated columns and semicolon-separated rows. Use closed exact scalar expressions and an optional literal \"complex\" domain for explicit complex matrices. Use vpa(A,digits) for a lossless high-precision matrix and index individual entries for binary64 conversion."}
        ,{"cubic_root_partition","Classify the exact real roots of a rational cubic parameter family.",R"HELP(syms t real;
record partition=sympoly("cubic_root_partition",[1;0;-3;t],t);
mathdisplay(partition.value);)HELP","Use an exact [a;b;c;d] column for a*x^3+b*x^2+c*x+d. The solver retains source poles, leading-coefficient drops and repeated roots. It verifies admitted rational samples using exact Sturm counts. Use an ordered column of two to four parameters for guarded semialgebraic regions. Use options(rhs=point) with an exact rational scalar or matching column."}
        ,{"quadratic_root_partition","Classify real and complex root counts across exact real parameters.",R"HELP(syms t real;
record regions=sympoly("quadratic_root_partition",[t;0;(t-1)/(t+1)],t);
display(regions.text);)HELP","One parameter gives intervals and isolated boundaries. A column of two to four parameters gives exact sign-guarded regions. The summary columns are degree, real count, complex count, maximum multiplicity and domain admission. Pass a matching exact rational point with options(rhs=sample)."}
        ,{"symfeasible","Check whether an exact real rational condition admits an assignment.",R"HELP(syms x real;
record fit=symfeasible(sympredicate("and",sympredicate("eq",x^2,2),sympredicate("gt",x)));
display(fit.text);
syms y real;
record box_check=symfeasible(sympredicate("gt",x^2+y^2,3),options(),
    options(box=options(x=options(lower=-1,upper=1),y=options(lower=-1,upper=1))));
display(box_check.text);
record regions=symfeasible(sympredicate("eq",y^2,x),options(),options(parameter=x,exists=y));
display(regions.regions);)HELP","Use exact predicates with optional named bindings. The optional third record supplies a finite box or real quantifiers. With FLINT, use options(parameter=x,exists=y) or forall=y, or specify distinct outer and inner quantifiers in nested options records. For two free coordinates, use options(parameters=[x;y],exists=z) or forall=z. Check region_connectivity_complete before interpreting the planar region count. Inspect projection_complete, regions and the certified endpoints in data. region_samples gives approximate coordinates for plotting the projected truth at exact cell samples. Inconclusive problems preserve unknown."}
        ,{"sympredicate|symtruth|sympiecewise|symselect","Evaluate exact real conditions and specialize ordered scalar branches.",R"HELP(syms x real; record piece=sympiecewise(sympredicate("lt",x),-x,x); record selected=symselect(piece,options(x="-1/3")); mathdisplay(selected.value);)HELP","Use lt, le, eq, ne, ge, gt, and, or and not. The defined predicate tests the domain of an exact real expression. The algebra_property predicate checks exact evidence for a property of an immutable algebra. symtruth reports true, false or unknown. symselect stops on an unresolved earlier condition and checks a selected branch's own domain. Decimal text preserves exact bindings."}
        ,{"reduce_dimensionless_search","Group a finite exact search by physical dimensionless combinations.",R"HELP(symbolic_matrix D=symexactmatrix("[1,1,2;-1,0,-1]");
symbolic_matrix C=symexactmatrix("[1,2,1/10;2,3,3/10;1,3,1/10]");
record reduced=symadvanced("reduce_dimensionless_search",D,C);
mathdisplay(reduced.value);)HELP","Use strictly positive rational candidates with one row per point. Value rows contain the class number and the first candidate in that class. group_exponents and group_values give the exact monomial signatures. Reuse a representative when the search objective depends only on these groups."}
        ,{"shapley_finite","Attribute response variance exactly on a dependent finite joint support.",R"HELP(symbolic_matrix X=symexactmatrix("[0,0;0,1;1,0;1,1]");
record s=symadvanced("shapley_finite",X,options(weights=symexactmatrix("[3;1;1;3]"),response=symexactmatrix("[0;0;1;1]")));
mathdisplay(s.effects);)HELP","Supply exact rational support coordinates, weights and one response per row. The report checks the conditional variances and returns exact Shapley effects and variance contributions. A constant response returns zero contributions with has_effects=0."}
        ,{"shapley_gaussian_polynomial","Compute exact Shapley effects of Gaussian inputs on polynomial responses.",R"HELP(syms x y real;
record g=sympoly("shapley_gaussian_polynomial",x^3,[x;y],options(covariance=symexactmatrix("[1,1/2;1/2,1]")));
mathdisplay(g.effects);)HELP","Accepts 1 to 5 Gaussian inputs, exact rational means and covariance, and responses through degree four. Exact conditional replica moments include continuous input dependence."}
        ,{"shapley_student_t","Attribute quadratic response variance for dependent Student t inputs.",R"HELP(syms x y real;
record s=sympoly("shapley_student_t",x^2,[x;y],options(scatter=symexactmatrix("[1,0;0,1]"),dof=6));
mathdisplay(s.effects);)HELP","Accepts 1 to 5 inputs, a rational positive-definite scatter matrix, rational dof greater than four and optional exact mean. The shared scale induces dependence with diagonal scatter. Read explained_variances in binary subset order and effects for normalized shares."}
        ,{"certify_rational_dimension_scales","Certify scales with shared nonmonomial rational uncertainty.",
            "record s=sympoly(\"certify_rational_dimension_scales\",D,[u;v],options(anchors=[1;2],anchor_maps=A,lower=L,upper=U));",
            "Checks positivity on a shared rational box, retains exact cancellations, and bounds scales and reciprocals using directed roots."}
        ,{"shapley_polynomial_density","Attribute nonlinear variance for dependent continuous polynomial densities.",
            "record s=sympoly(\"shapley_polynomial_density\",x*y,[x;y],options(density=2+x+y+x*y,lower=[0;0],upper=[1;1]));",
            "Computes exact conditional moments when the quotient divides and certified allocation intervals otherwise. Inspect outcome and exact_subset_count."}
        ,{"dimension_scales","Select exact scales from independent physical dimension anchors.",R"HELP(symbolic_matrix D=symexactmatrix("[1,1,0;0,-1,1]");
record scales=symadvanced("dimension_scales",D,options(anchors=symexact([1;2]),anchor_scales=symexact([3;2])));
mathdisplay(scales.value);)HELP","The dimension matrix has one column per quantity. Supply one-based independent anchor columns and their positive rational scales. Every quantity receives an exact rational scale and reciprocal when the anchor product has a rational value. Use paired anchor_lower and anchor_upper for uncertain positive anchor boxes, with optional root_bits. The interval report returns certified scale and reciprocal bounds, including outward rational brackets for irrational endpoints."}
        ,{"common_linear_lyapunov","Verify one exact quadratic metric on a rational vertex family.",R"HELP(symbolic_matrix A=symexactmatrix("[-2,1;0,-2;-1,0;1,-1]");
record proof=symadvanced("common_linear_lyapunov",A,options(rate="1/4"));
mathdisplay(proof.value);)HELP","Stack vertex matrices vertically. An exact common metric and verified decay rate apply to their entire convex hull."}
        ,{"linear_lyapunov","Solve an exact Lyapunov equation and classify Hurwitz stability.",R"HELP(record C=symadvanced("linear_lyapunov",symexactmatrix("[-1,2;0,-3]"));
mathdisplay(C.value);)HELP","Accepts rational square matrices of order 1 to 4. The default positive definite weight is the identity. A supplied weight goes in options(weight=Q). The kernel checks A transpose times P plus P times A equals minus Q and verifies exact positive definiteness."}
        ,{"nondimensional_ode","Rescale an exact autonomous ODE and its observations.",R"HELP(syms x real;
record out=sympoly("nondimensional_ode",-3*x^2,x,options(state_scales=symexact("2"),time_scale="1/6"));
mathdisplay(out.value);)HELP","Use one strictly positive rational scale per state and time. The returned vector field is expressed in the scaled coordinates. Pass initial_state and observations to convert them together. Exact inverse checks cover each returned formula."}
        ,{"symform interior|symform lie","Contract or Lie differentiate an exact real differential form.",R"HELP(syms x y real;
mathdisplay(symform("interior",[0;x],[x;y],options(degree=1,vector=[x;-y])));)HELP","Supply one vector-field component per coordinate. Forms use increasing coordinate tuples. The Lie derivative uses Cartan's formula and retains the original form degree."}
        ,{"regular_chains","Find certified triangular regular chains of exact rational polynomial ideals.",R"HELP(syms x y t real;
record chain=sympoly("regular_chains",[x^37-t^41;y^43-t^47],[x;y;t]);
mathdisplay(chain.value);)HELP","Each row lists a chain number and an equation. Initials are checked for regularity and saturated exactly. Read complete before using the chains on their own. Saturated ideals and unresolved branches are available separately. See docs/regular-chain-decomposition.md."}
        ,{"ideal_decompose","Decompose supported exact multigenerator polynomial ideals into primary components.",R"HELP(syms x y real;
record components=sympoly("ideal_decompose",[(x^2-2)^2;y^2-2],[x;y]);
mathdisplay(components.value);)HELP","Finite quotients use a checked separating linear form and CRT projectors. For larger finite quotients with small reduced support, the method lifts projectors exactly from the radical without enumerating the full quotient. Positive-dimensional cases include factor and saturation splits, graph charts, polynomial extensions and generic fibres over rational functions. Use generic_first=1 to try a generic fibre before the other localization routes. Set max_fibre_dimension above its default of 16 (up to 32) to try sparse certificates for larger fibres, including noncyclic algebras with independent nilpotent directions. A larger finite generic fibre can also split at a factor of an exact coordinate eliminant, with separate verification of the saturation and closed branches. Use max_projections to bound base coordinate choices (default 4, up to 16). The checked scope may leave unresolved ideals. Value rows list [component number, generator]. Check complete before using the intersection. See docs/multigenerator-ideal-decomposition.md."}
        ,{"principal_primary","Decompose a rational principal polynomial ideal and retain its primary multiplicities.",R"HELP(syms x y real;
record components=sympoly("principal_primary",(x+y)^2*(x-y)^3,[x;y]);
mathdisplay(components.value);)HELP","Supply one exact polynomial in one to four variables. Each row shows an irreducible factor and its primary power. The report also provides the multiplicities, normalized generator and radical generator. Uses optional FLINT for nonconstant factorization. Distinct multivariate components may intersect."}
        ,{"primary_univariate","Decompose a rational univariate ideal and verify its CRT projectors.",R"HELP(syms x real;
record decomposition=sympoly("primary_univariate",(x-1)^2*(x+1)^3,x);
mathdisplay(decomposition.value);)HELP","Use one polynomial coordinate and up to eight rational generators of degree at most 32. The report returns the monic ideal and radical generators, Bezout multipliers, and rows containing an irreducible base factor, its primary power, and a CRT projector. Nonconstant primary factorization uses optional FLINT."}
        ,{"zero_dimensional_radical","Compute a verified radical and classify points of a finite rational polynomial ideal.",R"HELP(syms x y real;
record r=sympoly("zero_dimensional_radical",[(x^2-1)^2;y*(y^2+1)],[x;y],options(sign=x-1));
mathdisplay(r.value);)HELP","Uses exact quotient traces and verifies nilpotent generators and a trace congruence. The report separates multiplicity from distinct real and complex points. An optional polynomial sign probe classifies the real points by sign."}
        ,{"shape_primary_decomposition","Decompose a verified shape ideal into primary components over the rationals.",R"HELP(syms x t real;
record parts=sympoly("shape_primary_decomposition",[x-t^2;(t-1)^2*(t+2)*(t^2+1)^3],[x;t]);
mathdisplay(parts.value);)HELP","List the candidate parameter coordinate last. Each row gives the generators of one primary component. Separate rows give prime radicals and CRT idempotents. The kernel checks exact nilpotence indices. Irreducible factorization uses optional native FLINT."}
        ,{"shape_position","Find and verify lexicographic shape position of an exact rational polynomial ideal.",R"HELP(syms x t real;
record points=sympoly("shape_position",[x-t^2;(t-2)^2*(t^2+1)],[x;t]);
mathdisplay(points.value);)HELP","List the candidate parameter coordinate last. The triangular ideal has two exact inclusion certificates. A square-free parameter polynomial and exact real and complex point counts are available through degree 32. Other outcomes distinguish the empty set, positive dimension and zero-dimensional ideals outside shape position."}
        ,{"ode_taylor","Compute verified exact coefficients for a polynomial initial-value problem.",R"HELP(syms x real;
record s=sympoly("ode_taylor",x^2,x,options(initial=1,degree=8));
mathdisplay(s.value);)HELP","Use up to four states with closed rational initial values and Taylor degree 1 to 16. For a nonautonomous field, append time to the coordinate column and use non_autonomous=1 with optional exact t0. The result is local coefficient data with an exact truncated residual check."}
        ,{"fuchsian_matrix_monodromy","Certify closed-path continuation of a complex linear system with commuting residues.",R"HELP(symbolic_matrix path=symexactmatrix("[-1,-1;1,-1;1,1;-1,1;-1,-1]");
record result=symadvanced("fuchsian_matrix_monodromy",path,symexactmatrix("[0,0]"),symexactmatrix("[0,1;0,0]"));
mathdisplay(result.imaginary_value);)HELP","Use exact rational path and pole pairs, and stack one rational square residue of order two to four per pole. The winding-weighted sum must be nilpotent and all residue pairs must commute."}
        ,{"trajectory_identifiability","Certify global agreement of parameters for identical exact trajectories.",R"HELP(syms x a xr ar u real;
record r=sympoly("trajectory_identifiability",[a*u;x],x,options(parameters=a,replica=[xr;ar],inputs=u,input_law=u,input_initial=1));
display(r.parameter_statuses);)HELP","Study two model copies under the same known input. Supply exact input_law or implicit input_derivatives and input_residuals. Use input_branch to select a verified nonlinear rational rate graph. A verified differential closure also allows exact ambiguity witnesses."}
        ,{"constrained_output_eliminate","Eliminate hidden states from exact output jets under a given input differential law.",R"HELP(syms x u y y1 y2 real;
record r=sympoly("constrained_output_eliminate",[u*x;x^2],x,options(inputs=u,input_law=u,jets=[y,y1,y2]));
mathdisplay(r.value);)HELP","Give one explicit derivative per known input or use implicit input_derivatives and input_residuals, and one row of consecutive output-jet symbols per observation. The result retains the known inputs, clock, parameters and the implicit regularity guard."}
        ,{"input_residuals|implicit_input_law","Certify an implicit known input law for trajectory analysis and elimination.",R"HELP(syms x u du y y1 y2 real;
record r=sympoly("constrained_output_eliminate",[u*x;x^2],x,
    options(inputs=u,input_derivatives=du,input_residuals=(u+1)*(du-u),jets=[y,y1,y2]));
mathdisplay(r.input_derivative_graph);)HELP","Declare derivative symbols in input order. The solver certifies a full-column-rank affine rate graph, or checks an exact rational input_branch for nonlinear laws. It differentiates polynomial input_constraints and retains all determinant and denominator exclusions."}
        ,{"differential_identifiability","Check generic local recovery of initial states, parameters and rational combinations.",R"HELP(syms x a b real;
record study=sympoly("differential_identifiability",[a+b;x],x,options(parameters=[a;b],combinations=a+b));
display(study.combination_statuses);)HELP","Uses exact rational dynamics and total-derivative rank certificates. Supply time as an optional clock, and input_jets as rows [u,u1,...] of known independent input derivatives. The rank holds these fixed. Read closure, parameter_rank, domain_conditions and regularity_conditions before applying the generic local result."}
        ,{"differential_characteristic_decompose","Decompose exact scalar or coupled implicit differential polynomials into verified charts, including supported free-rate branches.",R"HELP(syms x v a real;
record branches=sympoly("differential_characteristic_decompose",[v^2-4*x;a-2],[x;v;a]);
mathdisplay(branches.value);)HELP",
            "Uses an exact regular chart and descends in derivative order on the persistent singular locus. Read complete and unresolved for the coverage."}
        ,{"differential_decompose","Find verified localized differential prime branches of polynomial constraints.",R"HELP(syms x y real;
record branches=sympoly("differential_decompose",[y^2-1;0],[x;y],options(constraint=x));
mathdisplay(branches.value);)HELP","Checks differential closure of one to four constraints, including an optional explicit clock. Supply control_fields as one row per state and up to four rational input columns to certify joint invariance for arbitrary smooth controls. Supported ordinary primary decompositions refine nonlinear stabilized ideals. Source poles and unresolved branches remain in the report."}
        ,{"dae_analytic_lift","Certify a local analytic trajectory through a singular DAE jet, including supported charts with selected free rates.",R"HELP(syms x v real;
record lifted=sympoly("dae_analytic_lift",v^2-x,[x,v],options(initial_jet=symexact([0,0])));
mathdisplay(lifted.value);)HELP","The scalar search checks rational state or velocity graphs and removable singular pivots. For a supplied chart, list independent coordinates first, then dependent coordinates. Supply an exact anchor, rates for independent coordinates, the source state embedding and any implicit chart equations. The report verifies local analytic existence and uniqueness within that chart. Other ambient branches may exist."}
        ,{"dae_decompose","Verify first-jet branches and hidden constraints of an exact polynomial DAE.",R"HELP(syms x z u v real;
record branches=sympoly("dae_decompose",[u-x;z^2-1],[x;z],options(velocities=[u;v]));
mathdisplay(branches.value);)HELP","Supply one derivative symbol per state. Square systems with nonsingular domains use regular first-jet analysis. Globally singular square systems and rectangular systems can use repeated exact tangency and velocity elimination to certify a polynomial jet graph. Singular candidates of mixed-rank square systems may be resolved by persistent jet graphs or exact polynomial continuations of regular branches. Read complete, singular_status, regular_component_count and singular_component_count. Supply time for an explicit clock and nonzero for domain restrictions."}
        ,{"differential_jet_fiber","Count initial state and parameter points compatible with exact measured output derivatives.",R"HELP(syms x a real;
record result=sympoly("differential_jet_fiber",[a*x;x^2],x,options(parameters=a,measured=symexactmatrix("[1,1]")));
mathdisplay(result.value);)HELP","Measurements are rows of outputs and columns of derivative orders zero through three. Rational source poles are excluded. The report concerns the supplied finite data and distinguishes unresolved positive-dimensional fibers."}
        ,{"differential_eliminate","Verify algebraic relations among output and input derivatives.",R"HELP(syms x y y1 real;
record out=sympoly("differential_eliminate",[x^2;x^2],x,options(jets=[y,y1]));
mathdisplay(out.value);)HELP","List the state equations followed by the observations. Each jet row lists a declared value and successive derivatives from left to right. Optional input_jets supplies external derivatives and parameters supplies constant symbols. Returns a verified basis of a finite jet ideal, with source-domain exclusions recorded separately. Supply branch as a column of polynomial expressions to set equal to zero. The solver checks invariance and preserves source exclusions on that branch."}
        ,{"observable_ode","Eliminate hidden coordinates for a closed polynomial observation.",R"HELP(syms x y real;
record out=sympoly("observable_ode",[x;x^2-y;y],[x;y],options(max_order=4));
mathdisplay(out);)HELP","Pack the autonomous exact polynomial field followed by one observation. The search finds the lowest-order constant-coefficient linear ODE for that observation within the bound and checks it by exact substitution. Output coefficients are constant term, then y and its derivatives."}
        ,{"multilinear_words","Enumerate fully bracketed words and quotient by a supplied rational identity span.",R"HELP(record w=symadvanced("multilinear_words",3,options(permutations="fixed",
    identities=symexactmatrix("[1,-1]")));
display(w.word_labels);
mathdisplay(w.projection);)HELP","Degrees 1 through 5 are available. By default there is one word for each permutation and binary bracketing of x1 through xN. Fixed mode keeps the original leaf order. Optional exact identity rows have one column per enumerated word. The quotient uses only the supplied fixed-degree span. The entries of value are its basis word indices, and projection gives the exact coordinates of every word."}
        ,{"polynomial_multiplication_family","Classify a supplied polynomial multiplication family over the reals.","symstructure(\"polynomial_multiplication_family\",A,options(parameter=t,first=P,second=Q));","Supply exact rational n-by-n squared ordered-product directions for A+tP+t squared Q. The optional second direction gives a quadratic family. The result certifies associativity, commutativity, fixed-unit and joint parameter loci."}
        ,{"associative_deformation","Check and lift an associative product direction through second order.",R"HELP(algebra D=builtin_algebra("dual");
symbolic_matrix direction=symexactmatrix("[0,0,0,0;1,0,0,2]");
record lift=symstructure("associative_deformation",D,direction);
display(lift.outcome);)HELP","Accepts an exact rational algebra of dimension 1 through 3 and an n-by-n² direction matrix. Columns enumerate ordered input basis pairs, with the right index changing fastest. The report checks first-order associativity and gives a verified second-order correction or an exact obstruction. The unit is free to move."}
        ,{"subspace_closure","Derive exact closure equations on a fixed-rank subspace chart.",R"HELP(algebra D=builtin_algebra("dual");
syms t real;
record c=symstructure("subspace_closure",D,options(chart=[1;t],pivots=1,kind="subalgebra"));
mathdisplay(c.value);)HELP","Choose the subalgebra or ideal closure kind. The supplied pivot rows of the n-by-k chart must form the identity. Ordered products are in the subspace exactly when the returned residual matrix is zero. Source domain guards are retained. This supplies chart equations and does not globally solve their parameter loci."}
        ,{"coordinate_spaces","Classify fixed-dimension coordinate subalgebras and ideals.",R"HELP(algebra H=builtin_algebra("quaternion");
record spaces=symstructure("coordinate_spaces",H,options(dimension=2,kind="subalgebra"));
mathdisplay(spaces.value);)HELP","Classifies every indicated span of a subset of the declared basis for rational algebras of dimension 1 through 10. Each result column is a 0/1 membership vector for one closed space. The data field preserves exact rejecting basis products. Non-coordinate spans are outside the enumeration."}
        ,{"product_tensor|commutator_tensor|associator_tensor","Build and contract exact algebra tensors from the ordered multiplication table.",R"HELP(algebra O=builtin_algebra("octonion");
record T=symstructure("associator_tensor",O);
display(T.first_pair);)HELP","Supports exact rational tables of dimension 1 to 8. Rows are outputs. Columns flatten ordered input basis indices with the last input fastest. Use options(left=a,middle=b,right=c) for an associator or options(left=a,right=b) for a product or commutator, with exact symbolic elements of the same algebra. The kernel verifies the tensor and classifies symmetry under adjacent input swaps."}
        ,{"solve_left|solve_right","Solve an ordered multiplication equation exactly in a rational algebra.",R"HELP(algebra D=builtin_algebra("dual");
record result=symstructure("solve_left",D,options(multiplier=symexactmatrix("[0;1]"),rhs=symexactmatrix("[0;2]")));
mathdisplay(result.value);)HELP","solve_left solves p*x=b and solve_right solves x*p=b. Read solve_kind and has_solution. Use value plus the span of the nullspace for an affine family. A verified left_witness and its nonzero target pairing certify inconsistency."}
        ,{"symoperator","Return an exact ordered algebra multiplication matrix.",R"HELP(use_algebra("A_gamma",gamma=1); p=symfromcomponents(symexactmatrix("[0;1;0;0;0]")); mathdisplay(symoperator(p,"left"));)HELP","Choose left for p*x or right for x*p. The matrix uses the algebra's exact structure constants and retains the element's conditions. Use exact_matrix for ordered equations over rational coefficients."}
        ,{"modular_eliminate|modular_saturate","Compute certified elimination and saturation ideals over a prime field.",R"HELP(syms x y real;
record eliminated=sympoly("modular_eliminate",[x-y^2;x^2-1],[x;y],options(prime=5,eliminate=1));
record saturated=sympoly("modular_saturate",[x^2*y;x*y^2],[x;y],options(prime=5,factor=x));
mathdisplay(saturated.value);)HELP","Elimination removes the chosen leading lexicographic variables. Saturation eliminates an auxiliary inverse of the factor. Each saturation certificate row expresses factor^k times its output generator using the original inputs. The powers appear in saturation_exponents."}
        ,{"modular_primary_decompose","Certify primary components of prime-field polynomial ideals.",R"HELP(syms x y real;
record result=sympoly("modular_primary_decompose",[(x^2+x+1)^2;y^2-y],[x;y],options(prime=2));
mathdisplay(result.value);)HELP","Use prime p at most 257 and up to four variables. Exact Frobenius kernels and orthogonal projectors certify finite quotients of dimension at most 24. Disjoint monomial factors give positive-dimensional decompositions, including embedded components and free polynomial variables. Read complete, radical_components and krull_dimension."}
        ,{"modular_groebner|modular_normal_form","Compute verified Gröbner bases and normal forms over a prime field.",R"HELP(syms x y real;
symbolic_matrix G=[x*y-1;y^2+1];
record b=sympoly("modular_groebner",G,[x;y],options(prime=5));
record n=sympoly("modular_normal_form",x^2+1,[x;y],options(prime=5,rhs=G));
mathdisplay(b.value);)HELP","Returns canonical residues in 0 through p-1. Exact rational coefficients require denominators invertible modulo p. Supports up to four variables, eight generators and lex, grlex or grevlex. The certificate has one column per original generator."}
        ,{"modular_matrix","Compute certified exact matrix spaces over a prime field.",R"HELP(record fit=symadvanced("modular_matrix",symexactmatrix("[1,2;3,4]"),options(prime=5)); mathdisplay(fit.value);)HELP","Accepts a 1–16 by 1–16 exact integer matrix and a prime modulus from 2 to 2147483647. Returns canonical residues, RREF, rank, nullspace and verified inverse row transformations."}
        ,{"algebraic_field|algebraic_matrix","Compute exactly in a finite algebraic extension of the rationals.",R"HELP(syms a real;
symbolic_matrix modulus=symexact([-1;-1;0;1]);
record field=sympoly("algebraic_field",[a^3-a-1;1/a],a,options(modulus=modulus,lower="1",upper="3/2"));
mathdisplay(field.value);)HELP","Optional FLINT certifies a degree 2 to 32 irreducible modulus. List its coefficients from constant to highest power. Each input expression yields a row of exact power-basis coefficients. An optional rational interval isolates one real root. For a nonreal embedding, use complex_box with exact real and imaginary bound rows. algebraic_matrix checks exact matrix identities and can solve with a column rhs."}
        ,{"field_ideal","Compute exact polynomial ideals over a number field or finite extension.",R"HELP(syms a x real;
record r=sympoly("field_ideal",x-a,a,options(modulus=symexactmatrix("[-2;0;1]"),parameters=x,mode="normal_form",query=x^2-2));
display(r.membership_count);)HELP","Use exact rational modulus coefficients. Set prime to work in a finite extension. The native kernel certifies reduced Groebner bases and normal forms. It also supports elimination, saturation, intersection, univariate GCD, resultant and square-free decomposition."}
        ,{"algebraic_system_cases","Find real rank and solve charts over an exact algebraic coefficient field.",R"HELP(syms a x real;
record r=sympoly("algebraic_system_cases",x-a,a,options(modulus=symexactmatrix("[-2;0;1]"),lower="1",upper="3/2",parameters=x));
mathdisplay(r);)HELP","Use a real isolating interval, one to four symbolic parameters and an exact matrix up to four by four. Add rhs for exact conditional solves or point for exact substitution. A point in a larger real number field can use specialization_field=options(generator=b,modulus=g,lower=l,upper=u[,image=e]). Studio verifies the embedding and preserves the original denominator domain."}
        ,{"algebraic_embed","Embed one exact number field into another and transport its elements.",R"HELP(syms a b real;
symbolic_matrix f=symexact([-2;0;1]);
symbolic_matrix g=symexact([1;0;-10;0;1]);
record mapped=sympoly("algebraic_embed",[a;1/a],a,options(modulus=f,lower="1",upper="3/2",target=options(generator=b,modulus=g,lower="3",upper="13/4")));
mathdisplay(mapped.value);)HELP","Supply a target generator and irreducible rational modulus. An explicit target image can be checked formally or at two isolated roots. If both roots are isolated, the image may be omitted for a bounded, exactly verified search. Read embedding_status for an unresolved search or exact degree obstruction."}
        ,{"algebraic_compositum","Compute exact arithmetic in the joint field of two isolated algebraic roots.",R"HELP(syms a b real;
record right=options(generator=b,modulus=symexactmatrix("[-3;0;1]"),lower="1",upper="2");
record together=sympoly("algebraic_compositum",[a+b;a*b;1/(a+b)],a,
    options(modulus=symexactmatrix("[-2;0;1]"),lower="1",upper="2",target=right));
mathdisplay(together.value);)HELP","Uses two selected real or complex roots and returns exact coefficient rows in theta=a+c*b. The modulus and both generator images are exact. The selected root can be reused through lower and upper or complex_box. Supports input degree products up to 64 and resulting fields of degree at most 32."}
        ,{"algebraic_invariants","Compute exact trace, norm and minimal polynomials of number field elements.",R"HELP(syms b real;
record invariants=sympoly("algebraic_invariants",[b;b^2;2],b,options(modulus=symexact([1;0;-10;0;1])));
mathdisplay(invariants.minimal_polynomials);)HELP","The value rows contain trace, norm and minimal degree. Each row in the minimal_polynomials and characteristic_polynomials matrices gives coefficients from constant to degree order, padded with zeros to the field degree."}
        ,{"rational_system_cases","Partition a rational matrix's real parameter domain by exact rank.",R"HELP(syms x y real;
record cases=sympoly("rational_system_cases",x/(x+y),[x;y],options(rows=1,columns=1));
mathdisplay(cases);)HELP","Use 1–4 real parameters and 1–4 rows and coefficient columns. Two to four parameters require optional FLINT. Source poles remain excluded after cancellation. Include a right-hand-side column and augmented=1 for an augmented system. The rhs option specializes exact coordinates in the declared order. Verified polynomial graphs and Sturm signs can decide some nonlinear branches, including rank at irrational points. Other nonlinear branches may remain unresolved."}
        ,{"polynomial_factorization|squarefree","Factor exact rational polynomials and recover repeated-factor multiplicities.",R"HELP(syms x y real;
record factors=sympoly("factor",(-5/6)*(x+y)^3*(x-y)^2,[x;y]);
mathdisplay(factors);)HELP","Use sympoly with factor, squarefree or gcd and exact rational coefficients. FLINT supports the bounded multivariate routes with up to four variables, total degree at most 32 and 256 input terms. Factor reports retain a separate exact unit and typed factor and multiplicity columns. Exact product or cofactor identities are checked by Studio; the factor classifications use FLINT."}
        ,{"rational_field|rational_matrix","Compute with exact rational functions of real parameters.",R"HELP(syms x y real;
record reduced=sympoly("rational_field",[(x^2-y^2)/(x-y);1/(x+y)],[x;y]);
mathdisplay(reduced.value);)HELP","Retains original denominator exclusions after cancellation. With rational_matrix, obtain exact generic RREF, rank, spaces and optional column rhs solution on the reported pivot domain. Use FLINT for two to four parameters."}
        ,{"rational_canonical","Compute rational canonical companion blocks and a verified similarity basis.",R"HELP(symbolic_matrix A=symexactmatrix("[1,1/2,0;0,1,0;0,0,2]");
record form=symadvanced("rational_canonical",A);
mathdisplay(form.value);)HELP","Accepts exact rational square matrices of order 1 to 8. Verifies A*similarity=similarity*value and both inverse identities. Each invariant_coefficients row stores a monic invariant factor from constant to highest power, padded with zeros. invariant_degrees gives its degree. Characteristic and minimal coefficients are columns in the same order."}
        ,{"smith_form","Compute Smith invariant factors and both exact unimodular transformations.",R"HELP(record form=symadvanced("smith_form",symexactmatrix("[-4,-6;2,8;6,14]")); mathdisplay(form.invariant_factors);)HELP","For bounded exact integer matrices. The kernel verifies left_transform*A*right_transform=value, both determinants and the positive divisibility chain."}
        ,{"hermite_form","Compute the row Hermite form and exact integer row transform.",R"HELP(record fit=symadvanced("hermite_form",symexactmatrix("[2,4;3,9]")); mathdisplay(fit.value);)HELP","For bounded exact integer matrices. Returns the row Hermite form in value, the unimodular transform and its determinant. The kernel verifies transform*A=value."}
        ,{"exactbinary","Convert the stored binary64 value to its exact fraction.",R"HELP(mathdisplay(exactbinary(0.1));)HELP","For the intended decimal fraction 1/10, use symexact(\"0.1\")."}
        ,{"evalf","Convert a symbolic expression to a numerical value.",R"HELP(mathdisplay(evalf(tan(5)));)HELP","Use evalf(expression) in a graphical math group or evalf(expression, options(x=...)) to bind symbols. Results use binary64 precision. In a worksheet, right-click a closed exact result and choose Evaluate Numerically to add its decimal below."}
        ,{"complex_enclosure","Compute rigorous rectangular complex enclosures.",R"HELP(symbolic_matrix B=symexactmatrix("[-2,-2;0,0]");
record r=symadvanced("complex_enclosure",B,options(function="sqrt",bits=160));
mathdisplay(r);)HELP","Rows give exact real and imaginary lower and upper endpoints. The optional FLINT ACB adapter supports arithmetic and conjugation, exp, log, sqrt, sin, cos, tan, sinh, cosh, tanh, asin, acos, atan, asinh, acosh, atanh, gamma, loggamma, erf and erfc. Check evidence and outcome before reusing value. A rectangle meeting a pole or crossing the principal branch cut can remain inconclusive."}
        ,{"irregular_riccati_connection","Find and verify a polynomial gauge for a two-state irregular system.",
            "record r=symadvanced(\"irregular_riccati_connection\", coefficients,options(rays=R));",
            "Provide exact rational rows for A11, A12, A21 and A22 in ascending powers of u=1/z. The solver searches two invariant graph charts and certifies a sector connection on admissible decay rays. Set rational_graph=1 to include primitive polynomial vector gauges with a rational coordinate graph."}
        ,{"coupled_stokes_connection","Certify the lateral Stokes matrix of a coupled triangular irregular system.",
            "record r=symadvanced(\"coupled_stokes_connection\",modes,coupling,options(direction=ray));",
            "Enter exact mode rows and one coefficient row per strict upper-triangular entry. Paths with two couplings may produce logarithmic Stokes entries. Longer paths are also supported when the internal poles cancel. The result gives complex interval bounds and exact Borel data."}
        ,{"irregular_auto_connection","Discover and verify a common constant basis for a Laurent matrix system.",
            "record r=symadvanced(\"irregular_auto_connection\",blocks,options(rays=R));",
            "Supply exact square Laurent blocks stacked by exponent. Studio searches for a constant triangularizing gauge over the Gaussian rationals. Supply rays to also certify a sector connection when the diagonal primitives are polynomial and the rays strictly decay."}
        ,{"irregular_polynomial_connection","Connect decay-normalized sector frames for polynomial exponential modes.",
            "record r=symadvanced(\"irregular_polynomial_connection\",modes,coupling,options(split=1,rays=R));",
            "Supply two exact complex decay rays and one Laurent coefficient row per upper-block entry. Mode columns are coefficients of u through u^8 in the reciprocal coordinate. Use strict_upper=1 instead of split for interacting strict-upper entries. The result gives certified complex bounds for Y_B = Y_A C and detects common power pullbacks."}
        ,{"irregular_stokes_connection","Certify a Stokes matrix at a triangular irregular pole.",
            "record r=symadvanced(\"irregular_stokes_connection\",modes,coupling,options(split=2,direction=ray));",
            "Checks exact Borel residues and reports Gaussian-rational jump coefficients and enclosing Stokes matrix entries."}
        ,{"special_function_enclosure","Enclose complex special functions and their analytic derivatives.",R"HELP(symbolic_matrix Z=symexactmatrix("[1/2,1/2;0,0]");
symbolic_matrix P=symexactmatrix("[0,0,0,0;1,1,0,0;1,1,0,0]");
record r=symadvanced("special_function_enclosure",Z,
    options(function="hypergeometric_2f1",parameters=P,parameter=1,order=1,bits=192));
mathdisplay(r.value);)HELP","The optional FLINT adapter certifies function values and derivatives on exact boxes at 32 to 2048 bits. Use order=1..8 and parameter=0 for the argument or 1 onward for a parameter row. For mixed partials give derivatives as an exact vector of argument and parameter orders with total at most eight. Mixed derivatives cover hypergeometric functions, Tricomi U, Hurwitz zeta and the Bessel families. Gauss parameter derivatives require |z| < 7/8. Use function=\"erfcx_asymptotic\" with terms=1..64 to enclose the positive real scaled complementary error function using a signed asymptotic remainder. Check outcome before using value."}
        ,{"fuchsian_singular_connection","Certify a connection matrix between Frobenius-normalized bases at two Fuchsian poles.",R"HELP(symbolic_matrix path=symexactmatrix("[1/16,0;15/16,0]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[1/2,0;0,0;1/2,-1/2;0,0]");
symbolic_matrix left_basis=symexactmatrix("[1,0;0,1]");
symbolic_matrix right_basis=symexactmatrix("[1,1;0,1]");
symbolic_matrix exponents=symexactmatrix("[1/2;0]");
record connection=symadvanced("fuchsian_singular_connection",path,poles,residues,
    options(left_basis=left_basis,right_basis=right_basis,left_exponents=exponents,right_exponents=exponents));
display(connection.text);
)HELP","Use distinct poles with verified exact bases. Supply left_jordan or right_jordan for a strictly upper-triangular nilpotent part within equal exponent groups. The operation encloses logarithmic normal forms for Jordan residues and noncommuting integer exponent gaps. The value has one row per connection entry and four columns of exact real and imaginary interval endpoints."}
        ,{"fuchsian_matrix_transport","Certify connection transport or closed-path monodromy for noncommuting Fuchsian systems.",R"HELP(symbolic_matrix path=symexactmatrix("[2,0;3,0]");
symbolic_matrix poles=symexactmatrix("[0,0;1,0]");
symbolic_matrix residues=symexactmatrix("[0,1,0;0,0,0;0,0,0;0,0,0;0,0,1;0,0,0]");
record r=symadvanced("fuchsian_matrix_transport",path,poles,residues,options(bits=128));
mathdisplay(r.value);)HELP","Path and pole matrices have exact rational real and imaginary columns. Stack the real part of each square residue, with optional matching imaginary_residues blocks. Supports order 1 to 8, 1 to 16 poles, 2 to 257 path vertices, bits from 32 to 512, and max_steps from 1 to 4096. Each row in value is one matrix entry in row-major order, with real lower, real upper, imaginary lower, imaginary upper endpoints. A path through a listed pole returns a diagnostic. bits controls the local tail target, and returned intervals include accumulated rounding and transport error."}
        ,{"complex_spectrum","Certify eigenvalue bounds for a real or complex rational matrix.",R"HELP(symbolic_matrix R=symexactmatrix("[1,4;0,2]");
symbolic_matrix Ipart=symexactmatrix("[3,-1;0,-2]");
record s=symadvanced("complex_spectrum",R,options(imaginary=Ipart,bits=128,max_bits=512,vectors=1));
mathdisplay(s.value);
if (s.has_eigenvectors==1) {
    mathdisplay(s.right_eigenvectors);
    mathdisplay(s.left_eigenvectors);
})HELP","The optional FLINT adapter accepts order 1 to 12 and 32 to 2048 bits. Each eigenvalue row gives real bounds, imaginary bounds and a count. With vectors=1, a simple certified spectrum may also give right eigenvectors as columns of R and left eigenvectors as rows of L, with L*R=I. Each eigenvector bound row is one row-major entry with four exact endpoints. Check has_eigenvectors before using them."}
        ,{"complex_matrix_function","Certify matrix functions, including principal square root, inverse square root and logarithm on real SPD inputs.",R"HELP(symbolic_matrix N=symexactmatrix("[0,2;0,0]");
record f=symadvanced("complex_matrix_function",N,options(function="phi1",bits=128));
mathdisplay(f.value);)HELP","Use exact rational real and optional imaginary matrices of order 1 to 8. Each row in value is one matrix entry in row-major order. Columns give real lower, real upper, imaginary lower and imaginary upper bounds. phi1 is defined by its entire power series and accepts singular matrices. FLINT uses 32 to 2048 working bits. For exp, sin, cos, sinh, cosh and phi1, the internal exponential block infinity norm is at most 256. Use sqrt, invsqrt or log for the principal value on exact real symmetric positive-definite matrices. The inverse square root satisfies A^(-1/2) A A^(-1/2)=I. An inconclusive outcome can occur for wide certified spectral intervals."}
        ,{"basis_dimensions","Infer the required SI dimensions of exact algebra structure coefficients.",R"HELP(algebra C=builtin_algebra("complex");
symbolic_matrix dims=symexactmatrix("[0,0,0,0,0,0,0;1/2,0,0,0,0,0,0]");
record r=symstructure("basis_dimensions",C,dims);
mathdisplay(r.value);)HELP","Columns of dims are SI exponents in order m, kg, s, A, K, mol, cd. Result rows identify each nonzero ordered structure coefficient and give the exact dimensions required by the basis. Incompatibility with dimensionless coefficients is reported separately."}
        ,{"ideal_syzygies","Generate exact polynomial relations between ideal generators.",R"HELP(syms x y real;
record relations=sympoly("ideal_syzygies",[x^2;x*y;y^2],[x;y]);
mathdisplay(relations.value);)HELP","Each row is a coefficient vector whose dot product with the original generator list is zero. The verified rows generate all polynomial coefficient relations in the supported rational problem."}
        ,{"reconstruct_recurrence|operator_series_recurrence","Reconstruct and verify an exact recurrence for power-series coefficients.",R"HELP(syms x n real;
symbolic_matrix prefix=symexactmatrix("[1;1;1/2;1/6;1/24;1/120;1/720;1/5040]");
record fit=sympoly("reconstruct_recurrence",prefix,n,options(max_order=2,max_degree=1,holdout=2));
record exact=sympoly("operator_series_recurrence",symexactmatrix("[-1;1]"),[x;n]);
mathdisplay(fit.value);)HELP","The fit uses exact rational coefficients and tests the candidate on held-out samples; this is finite evidence. The operator route independently verifies coefficient extraction and returns any initial coefficient constraints."}
        ,{"match_rational_ansatz","Find exact coefficients of a prescribed rational expression ansatz.",R"HELP(syms s real;
symbolic_matrix A=[1/(1+s),s/(1+s)];
record r=sympoly("match_rational_ansatz",A,s,options(target=(2-3*s)/(1+s)));
mathdisplay(r.value);)HELP","Columns are ordered candidate terms or individually lowered algebra words. Match a real rational target exactly. Use optional polynomial relations in auxiliary symbols. Value gives a particular solution and free directions by column. Read outcome to distinguish inconsistency, and domain_conditions for source exclusions."}
        ,{"differential_eliminate","Derive exact finite input-output jet equations.","record result=sympoly(\"differential_eliminate\",[t*u;t*x],x,options(time=t,jets=[y,dy,ddy],input_jets=[u,du,ddu],verify_relations=ddy-3*t*u-t^2*du));","Supply a declared time symbol for explicit time dependence. Optional proposed output equations are checked after independent exact substitution. The result retains source restrictions and gives algebraic relations for the requested finite orders."}
        ,{"fuchsian_monodromy","Certify closed-path continuation for a first-order scalar Fuchsian equation.",R"HELP(symbolic_matrix path=symexactmatrix("[1,0;0,1;-1,0;0,-1;1,0]");
symbolic_matrix poles=symexactmatrix("[0,0,1/3]");
record m=symadvanced("fuchsian_monodromy",path,poles);
mathdisplay(m.value);)HELP","Use exact rational path rows [real,imaginary] with matching first and last vertices, and exact pole rows [real,imaginary,residue]. Value is the phase in turns. Each solution picks up the same root-of-unity multiplier. Pole contacts report their one-based pole and edge indices."}
        ,{"operator_adjoint","Construct the formal adjoint of a real polynomial differential operator.",R"HELP(syms x real;
symbolic_matrix a=[0;x];
record r=sympoly("operator_adjoint",a,x);
mathdisplay(r.value);)HELP","Coefficients are in ascending derivative order. The calculation checks the Weyl recurrence against the Leibniz rule and reports self_adjoint for equality of the exact formal expressions."}
        ,{"variational_jets","Derive exact Euler–Lagrange equations and verify their energy balance.",R"HELP(syms q v a jerk snap real;
record r=sympoly("variational_jets",(a^2-v^2)/2,[q,v,a,jerk,snap]);
mathdisplay(r.value);)HELP","Use a real polynomial Lagrangian and one row of jets per coordinate, in orders 0 through 2, 4 or 6 for Lagrangians of order 1, 2 or 3. The result includes boundary momenta, the highest-derivative Hessian and the exact energy balance. Declare time with time=t. Supply generator=Q and optional boundary=B to check a vertical Noether charge. With constraints=G, Studio prolongs each holonomic position constraint through the solved highest jet and verifies the reaction and energy identities. Add constraint_anchor=A to check a column of exact lower jets in row order, followed by time and parameters when declared. A compatible anchor with nonzero constraint determinant verifies a local analytic constrained trajectory. Use rational_action=1 for an exact unconstrained rational action. The report retains the original nonzero denominator conditions, including canceled factors, alongside the verified momenta and energy balance."}
        ,{"operator_transform","Find exact operators for derivatives, antiderivatives or polynomial substitutions.",R"HELP(syms x real;
symbolic_matrix source_eq=[-1;x];
record pulled=sympoly("operator_transform",source_eq,x,options(operation="polynomial_pullback",map=x^2-1));
mathdisplay(pulled.value);)HELP","The exact polynomial operator has order one through four. Choose derivative, antiderivative or polynomial_pullback. The last uses an exact map and checks where it meets the source equation's singular set."}
        ,{"operator_closure","Recover an exact annihilator of sums or products of ODE solutions.",R"HELP(syms x real;
symbolic_matrix a=symexact([-1;1]);
symbolic_matrix b=[-1;x];
record r=sympoly("operator_closure",a,x,options(right=b,operation="product"));
mathdisplay(r.value);)HELP","Supply two exact homogeneous univariate differential operators of order one to four, with coefficients listed from order zero upward. The returned polynomial operator annihilates every indicated sum or product on regular input domains. Leading input coefficient exclusions are retained."}
        ,{"ramified_series","Compute exact formal Laurent and Puiseux branches at zero or infinity.",
            "record s=sympoly(\"ramified_series\",y^2-x-x^2,[x;y],options(leading=1,terms=5));",
            "Returns a coefficient column and Newton scaling with an exact residual certificate. Supply auto_refine=1,generator=g to discover real branches and branch=k to select one. A terminal algebraic coefficient uses the power basis defined by field_polynomial and field_isolator."}
        ,{"discover_rational_integrals|restrict_polynomial_flow","Find rational invariants from Darboux cofactors or reduce a flow on a polynomial chart.",
            "record g=sympoly(\"restrict_polynomial_flow\",F,X,options(chart=U,embedding=E,projection=P));",
            "Verifies exact first-integral and tangency identities. Point symmetry search also accepts denominator=Q."}
        ,{"search_time_symmetries|integrability_test|reduce_integral_level","Search polynomial symmetries and first integrals or restrict a flow to an exact regular leaf.",
            "record s=sympoly(\"search_time_symmetries\",F,X,options(time=t,degree=1));",
            "Checks time-dependent point generators and exact generic first-integral rank. The integral-level chart retains its nonzero slope guard."}
        ,{"operator_factor|common_left_multiple|greatest_common_right_divisor","Factor a differential operator on the right or find a common annihilator or solution equation.",
            "record g=sympoly(\"operator_factor\",L,x,options(search=\"rational_solution\",degree=4));",
            "A rational solution supplies its logarithmic derivative as a right factor. Use coefficient_field=\"rational\" with a supplied right divisor. For operator_closure, common_left_multiple encloses both solution spaces and greatest_common_right_divisor computes their intersection with exact ordered division and Bezout certificates."}
        ,{"exterior_power|higher_order_factor","Find a higher-order rational right factor from the companion exterior system.",
            "record f=sympoly(\"operator_factor\",L,x,options(search=\"exterior_power\",factor_order=2));",
            "An exact decomposable exterior solution determines the right factor. The solver checks the Wronskian equation, the Plucker minors and the ordered product. Use logarithmic_rate for a fixed hyperexponential Wronskian gauge."}
        ,{"fuchsian_rank_one|hyperexponential_factor","Search for a rational first-order right factor of a split regular-singular operator.",
            "record f=sympoly(\"operator_factor\",L,x,options(search=\"fuchsian_rank_one\"));",
            "Exact indicial roots give the residue combinations and polynomial degree bounds. Inspect outcome and rank_one_search_complete to distinguish proven absence from an unresolved limit. Supports an optional rational logarithmic_rate or an automatic trace gauge. Requires FLINT."}
        ,{"fuchsian_exterior|compound_indicial_factor","Discover rational higher-order right factors of regular-singular operators.",
            "record f=sympoly(\"operator_factor\",L,x,options(search=\"fuchsian_exterior\",factor_order=2));",
            "The search derives exterior gauges and degree bounds from exact compound indicial roots. It can recover rational exterior exponents from conjugate scalar exponents. Inspect exterior_search_complete and outcome for a certified or unresolved answer. Requires FLINT."}
        ,{"fuchsian_algebraic_rank_one|irreducible_pole_factor","Find rational first-order factors through algebraic finite pole fields.",
            "record f=sympoly(\"operator_factor\",L,x,options(search=\"fuchsian_algebraic_rank_one\"));",
            "Exact indicial norms and number-field trace equations identify all admissible Galois-equivariant residues, including poles off the real axis. Requires FLINT. Inspect rank_one_search_complete and outcome."}
        ,{"fuchsian_algebraic_exterior|algebraic_pole_exterior_factor","Discover rational right factors through higher-order pole-field indicial equations.",
            "record f=sympoly(\"operator_factor\",L,x,options(search=\"fuchsian_algebraic_exterior\",factor_order=2));",
            "Exact compound indicial norms over finite pole fields derive Galois-equivariant gauges. Exact Plucker conditions and ordered recomposition verify returned factors. Requires FLINT."}
        ,{"operator_compose|operator_apply","Compose exact differential operators in order or apply one to a polynomial.",R"HELP(syms x real;
symbolic_matrix derivative=symexact([0;1]);
record composed=sympoly("operator_compose",derivative,x,options(right=x));
record image=sympoly("operator_apply",composed.value,x,options(argument=x^3));)HELP","Coefficient columns list the multiplicative term first, then coefficients of successive derivatives. Composition applies the right operator first, and exact checks preserve the Leibniz terms. Supports unconditional rational polynomials in one declared real variable and up to order sixteen."}
        ,{"hypergeometric_series","Compute exact generalized hypergeometric coefficients and classify resonances.",R"HELP(record h=symadvanced("hypergeometric_series",[1,1,1],[2,2],options(order=6));
mathdisplay(h.value);)HELP","Supports up to six upper and six lower rational parameters. Use [] for an empty list. Rows give ascending powers. At compatible resonances, the first column is normalized and subsequent columns are independent free directions. The convergence field distinguishes a polynomial, an entire series, convergence inside the unit disk, and a divergent formal series. Check has_value before using the coefficient matrix."}
        ,{"gauss_series","Verify exact normalized Gauss hypergeometric Taylor coefficients.",R"HELP(record g=symadvanced("gauss_series",symexact("1/2"),symexact("1/2"),1,options(order=8));
mathdisplay(g.value);)HELP","Uses exact rational a, b, c and y(0)=1. Returns coefficients in increasing power order. A compatible resonant denominator yields particular and free-direction columns. An incompatible recurrence reports a checked nonzero obstruction."}
        ,{"certify_root","Certify roots and exclusions on a closed real scalar interval.",R"HELP(syms x real;
record r=sympoly("certify_root",exp(x)-2,x,options(lower=0,upper=1,bits=192,bisections=64));
mathdisplay(r.value);)HELP","The optional FLINT Arb adapter checks source conditions, endpoint signs and a derivative range. Outcomes distinguish a unique root, existence without uniqueness, a root-free interval, and an inconclusive result. Value holds exact rational bracket endpoints whenever existence is certified."}
        ,{"certify_range","Enclose a real symbolic expression on an exact box.",R"HELP(syms x real; record bound=sympoly("certify_range",1/x,x,options(lower=symexact("1"),upper=symexact("2"))); mathdisplay(bound);)HELP","The optional FLINT adapter gives directed exact endpoints. If a denominator or other guard cannot be certified throughout the box, the result stays inconclusive."}
        ,{"symadvanced","Run a supported advanced symbolic operation.",R"HELP(record r=symadvanced("flint_determinant",symexact([1,2;3,4])); mathdisplay(r);)HELP","Inspect execution, coverage, verification and conditions. FLINT operations require a configured FLINT SDK. Missing operations return unavailable_provider. When has_value is 1, value contains a typed result. See docs/ADVANCED_SYMBOLIC_SUPPORT.md."}
        ,{"quadratic_basis_change","Transform ordered multiplication using an exact real quadratic basis.",R"HELP(algebra H=builtin_algebra("quaternion");
symbolic_matrix T=symexactmatrix("[1,sqrt(2),0,0;0,1,0,0;0,0,1,0;0,0,0,1]");
record r=symstructure("quadratic_basis_change",H,T,options(radicand=2,embedding="positive_real"));
mathdisplay(r.value);)HELP","The source algebra needs exact rational structure constants. The kernel verifies both inverse products and each transformed ordered multiplication. Exact unit, conjugation, and metric data are available when the source declares them."}
        ,{"algebraic_basis_change|algebraic_table","Compute with exact algebraic structure constants and transform a basis.",R"HELP(use_algebra("A_gamma",gamma=1);
syms a real;
algebra H=builtin_algebra("quaternion");
symbolic_matrix T=[1,a,0,0;0,1,0,0;0,0,1,0;0,0,0,1];
record r=symstructure("algebraic_basis_change",H,T,options(generator=a,modulus=symexact([-1;-1;0;1]),lower="1",upper="3/2"));
mathdisplay(r.value);)HELP","The optional FLINT backend verifies an irreducible degree 2 to 16 modulus. For an explicit n-dimensional table, sympoly(\"algebraic_table\", table, a, options(modulus=f)) expects n^2 rows in ordered-product order and n output columns. Optional basis columns give new vectors in old coordinates. Supply left and right coordinate columns to compute an ordered product in the resulting basis. Reuse exact expressions by passing the same generator and modulus again."}
        ,{"search_isomorphism","Classify or search for an exact rational algebra isomorphism.",R"HELP(algebra D=builtin_algebra("dual");
record fit=symstructure("search_isomorphism",D,D,options(scope="signed_permutation"));
mathdisplay(fit.value);)HELP","Use signed_permutation for dimensions 1 through 8, with optional max_nodes. Use rational_unital_2d for a complete decision under all rational linear maps between unital tables of dimension two. It recovers undeclared units and compares their trace-zero generator squares. Use rational_quadratic_etale for square-free monogenic tables with rational and quadratic residue fields. Optional conjugate_factors chooses the quadratic conjugations. Every returned map passes the full ordered verifier."}
        ,{"verify_isomorphism","Verify an exact linear isomorphism between two rational algebra tables.",R"HELP(algebra D=builtin_algebra("dual");
record r=symstructure("verify_isomorphism",D,D,symexactmatrix("[1,0;0,2]"));
mathdisplay(r.inverse);)HELP","Columns give the target coordinates of each source basis vector. Checks both inverse identities, the multiplication of every ordered basis pair, and any declared unit. A candidate can fail with an exact witness and one-based indices."}
        ,{"sympoly|symstructure","Compute bounded exact polynomial and algebra structure results.",R"HELP(algebra H=builtin_algebra("quaternion"); mathdisplay(symstructure("derivations",H));)HELP","Use sympoly for rational polynomial certificates and symstructure for the selected multiplication table. Read the verification field for the kind of evidence."}
        ,{"curve_geometry","Compute the exact velocity and curvature of a rational space curve.",R"HELP(syms t real;
record c=sympoly("curve_geometry",[t;t^2;t^3],t);
mathdisplay(c.curvature_squared);)HELP","A three-entry rational column gives velocity (value), acceleration, squared speed, the curvature vector and squared curvature. The regular domain excludes original poles and zero velocity."}
        ,{"surface_geometry","Compute exact curvature of a rational surface chart.",R"HELP(syms u v real;
record s=sympoly("surface_geometry",[u;v;(u^2+v^2)/2],[u;v]);
mathdisplay(s.gaussian_curvature);)HELP","Three exact rational coordinates in two parameters give the Gram metric, unnormalized normal, weighted second form, and Gaussian and mean curvature fields. Original singularities and loss of immersion remain explicit."}
        ,{"integrating_factors|inverse_jacobi_multipliers","Find exact polynomial integrating factors and inverse Jacobi multipliers.",R"HELP(syms x y real;
record r=sympoly("integrating_factors",[x;-2*y],[x;y],options(degree=1));
mathdisplay(r.potentials);)HELP","Searches all rational polynomials through the selected degree 0 to 6 for an exact real planar field. Value contains a basis. The potentials matrix gives basis indices and independently verified first integrals. Each reciprocal is valid only where its chosen basis polynomial is nonzero."}
        ,{"quartic_sos","Classify nonnegativity and recover a Gram matrix for a real quartic.",R"HELP(syms x real;
record r=sympoly("quartic_sos",x^4-x^2+1,[x]);
mathdisplay(r.value);)HELP",
            "Supports exact rational univariate polynomials of degree at most four. Checks all real Gram parameters and returns a rational positive semidefinite matrix when one is reconstructed."}
        ,{"affine_sdp_line","Solve a one-variable semidefinite program with exact principal-minor signs.",R"HELP(syms t real;
record s=sympoly("affine_sdp_line",[t,1;1,t+1],[t]);
mathdisplay(s.value);)HELP",
            "Give a symmetric affine matrix of order 1 to 4. An optional exact objective coefficient multiplies the variable. The report checks the entire real line and isolates the optimal algebraic endpoint when a finite minimum exists."}
        ,{"poisson_synthesize","Recover an exact Poisson tensor for a supplied Hamiltonian and field.",R"HELP(syms x y z real;
record s=sympoly("poisson_synthesize",[(1+z)*y;-(1+z)*x;0],[x;y;z],
    options(hamiltonian=(x^2+y^2)/2,casimir=z));
mathdisplay(s.value);)HELP","Searches all constant skew tensors in 2 to 5 variables, or polynomial multiples of the cross-product tensor of a supplied Casimir in 3D. Verifies the Jacobi identity, Hamiltonian field and supplied Casimir exactly. See docs/poisson-tensor-synthesis.md."}
        ,{"poisson_structure","Check the Jacobi identity, Hamiltonian fields and Casimirs exactly.",R"HELP(syms x y z real;
symbolic_matrix P=[0,z,-y;-z,0,x;y,-x,0];
record r=sympoly("poisson_structure",P,[x;y;z],options(degree=2));
display(r.poisson_status);
mathdisplay(r.casimir_basis);)HELP","Supply a square exact tensor in two to five declared real coordinates. Check poisson_status and the exact residual matrices. The optional degree 1 to 3 searches the nonconstant polynomial space for Casimirs and a Hamiltonian of supplied dynamics. See docs/exact-poisson-structures.md."}
        ,{"metric_geometry","Compute exact Levi-Civita and curvature tensors for a rational-function metric.",R"HELP(syms r theta real;
symbolic_matrix G=[1,0;0,r^2];
record m=sympoly("metric_geometry",G,[r;theta]);
mathdisplay(m.connection);)HELP","Supply a symmetric square metric in 1 to 3 ordered real coordinates. The result includes Ricci curvature, the inverse metric, the connection, Riemann curvature, scalar curvature and determinant. Connection rows index (i,j) and columns k for Gamma^i_(j,k). Riemann rows index (i,j) and columns (k,l) for R^i_(j,k,l). Exact identities are verified on the declared nondegenerate domain. The optional FLINT backend supports the multivariate rational arithmetic."}
        ,{"symoriginal|symfrechet|symeulerlagrange|symform","Inspect ordered source and differentiate symbolic models.",R"HELP(use_algebra("A_gamma",gamma=1); pentarnion p; display(symoriginal((p*i)*j));)HELP","symoriginal shows the recorded operation tree and explicit multiplication grouping. symfrechet(F,X,u,v,w) applies a fixed-direction third derivative. Use up to 16 positional directions or options(directions=D) with up to 256 rows, optionally compressed with repeats. For derivatives through order 256 use options(order=k,indices=M) or options(order=k,symmetric=1). Dense output has at most 4096 entries."}
        ,{"symrule|symrewrite","Apply user-defined rules to explicitly ordered algebra expression trees.",R"HELP(use_algebra("A_gamma",gamma=1); pentarnion p; pentarnion q; pentarnion r;
record regroup=symrule("($a*$b)*$c","$a*($b*$c)");
record rewritten=symrewrite((p*q)*r,regroup);
display(rewritten.before,rewritten.after); mathdisplay(symcomponents(rewritten.value));)HELP","A $name captures a subtree. Operand order and grouping participate in matching. Specify an optional exact algebra property with requires or an exact symbolic predicate with when. History records the path and the full before and after trees for each step. Equality is unchecked."}
        ,{"symcoords|symtransform|symcompose|symmetric|symmap","Rewrite symbolic ODEs in a coordinate chart.","H=symcoords(M,\"hyperspherical5\"); N=symtransform(M,H);","Charts store an explicit forward map, local domains and the chain-rule transformed RHS. See examples/algebra-and-identities/symbolic-algebra-and-odes/coordinate-experiments.pw and specs/symbolic_workflows_v0_2.txt."}
        ,{"sym|symdiff|symsubs|symsimplify|symnumeric|symtext","Work with exact rational formal expressions.",R"HELP(record e=sym("(a*b)*c-a*(b*c)"); string text=symtext(e);)HELP","The native exact expression tree preserves ordered/nonassociative multiplication grouping. Differentiation/substitution do not invent commutativity or algebra identities. This is a bounded formal rational backend, not a general CAS or symbolic PDE solver. See examples/algebra-and-identities/symbolic-algebra."}
        ,{"analysisrecord|saveanalysis|loadanalysis","Save reproducible data-only research records.",R"(record r=analysisrecord("experiment",data,settings); saveanalysis("experiment.json",r);)","Record schemas, numerical settings, source/cache/backend identities and hashes support provenance. Loading validates data without executing source. See examples/research-tools-and-studio/reproducible-analysis; records do not certify mathematical conclusions."}
        ,{"evolve","Search with native genetic and evolutionary optimizers.",R"(record r=evolve(objective,initial,options(algorithm="jde",lower=-5,upper=5,seed=7));)","Algorithms jde,ide,cmaes,ga,nsga2 use pagmo2; native objective bodies are cached while parameters change. Bounded coordinates, log coordinates, budgets, shared workers and multiobjective Pareto output are explicit. Some upstream generations are serial. See examples/optimization-and-control/evolutionary-optimization and specs/evolution_v0_2.txt."}
        ,{"outputfcn|outputevery|iterationinfo","Monitor iterative optimization and draw live fitted models.",R"(function integer monitor(matrix x,record info=iterationinfo(),string state="iter"){return 0;} record r=minimize(objective,initial,options(OutputFcn=monitor));)","OutputFcn receives copied physical coordinates, available statistics and init/iter/done states. Return1 for clean stop. Ceres reports iterations; evolution generations; NLopt/root backends evaluation events. UI observation code may plot; numerical objective/residual/event bodies stay native. OutputEvery samples delivered events; no hidden objective evaluations. See examples/optimization-and-control/iteration-callbacks."}
        ,{"refinerows","Propose bounded joint parameter refinements.","record plan=refinerows(rows,classes,lower,upper,options(samples=16,explore=2,seed=42,round=1));","Use one classification per distinct candidate within a fixed experimental context. Code -1 means unresolved and code -2 reserves pending candidates. Proposals carry stable IDs and parent pairs. Pass plan.parameter_rows to discover or an existing discovery checkpoint."}
        ,{"searchrows","Generate a bounded joint Latin hypercube design.","matrix design=searchrows([-1,0],[1,2],options(samples=16,seed=42));","Supply finite real bound vectors in native model coordinate order. Each row is a full candidate for discover(...,options(parameter_rows=design)). Each nonfixed dimension has one sample per stratum and equal bounds fix the coordinate. The default seed is zero."}
        ,{"searchset|searchinterval|pentdirections|discoverplan","Declare bounded search domains and count native ODE candidates.","record p=discoverplan(model,initial_rows,options(parameters=options(a=searchset([1,2]))));","Continuous intervals require samples/method/seed. Initial rows contain every real coordinate; Pentarnions use five. pentdirections returns242 signed normalized directions. See specs/research_frontier_v0_2.txt and examples/dynamics-and-bifurcations/native-discovery."}
        ,{"discover|odeensemble|discoverstatus|experimentrun","Run, checkpoint and replay independent native ODE experiments.","record r=odeensemble(model,initial_rows,options(threads=4)); record one=experimentrun(model,r,1);","Independent solvers share one compiled RHS/Jacobian. Checkpoints skip completed cases. Replay preserves the original algebra and inputs."}
        ,{"exportexperiment","Save selected experiment plots with a native headless renderer.","record images=exportexperiment(model,r,options(ids=[1,3],kinds=\"series,trajectory2\",directory=\"plots\"));","Choose ids OR top_n with deterministic scoring. Control axes,dimensions,DPI,image/disk limits. enabled=0 creates no files. Separate hash-checked exportledgers permit resume; numerical results survive individual plot failures. Native bitmap output retains UTF8 metadata; GUI exports provide math typography."}
        ,{"periodicorbit|continueequilibrium|continueperiodic","Refine autonomous cycles and follow branches natively.","record r=periodicorbit(model,initial,options(period=6.3));","Shooting uses a phase condition, generated tangent equations and Floquet multipliers. Pseudo-arclength tracks equilibrium/periodic branches. Bifurcation markers remain sampled candidates until refined; inspect closure/neutral/error/status fields. See examples/dynamics-and-bifurcations/periodic-orbits."}
        ,{"pdesolve2|pdeslice","Solve and inspect real or five-component fields on a 2D grid.","record f=pdesolve2(reaction,x,y,initial,options(integrator=\"imex_euler\",threads=4)); matrix frame=pdeslice(f,2);","Initial shape is ny-by-nx, flattened x-fastest. RK4 or first-order implicit-diffusion/explicit-reaction IMEX Euler; periodic,constantDirichlet,homogeneousNeumann. Native shared workers also support 1D FD/P1-FE. Actual worker counts are reported. See examples/pdes-and-finite-elements/pde-patterns and parallel-pdes."}
        ,{"chartgeometry|geodesic","Compute native chart metrics, curvature, geodesics and transport.","record g=chartgeometry(embedding,[0.8,0.4]); record p=geodesic(embedding,[0.8,0.4],[0.1,0.2]);","Cached AD2 uses all2..5embeddingcoordinates. Induced Euclidean or explicitly supplied SPD metric; codimension-aware projectors/mean vector. Geodesics are chart-local RK4. Singular metrics fail; no metric is inferred from Pentarnion multiplication. See examples/geometry-and-physical-models/differential-geometry."}
        ,{"sensitivity","Run native Morris or Sobol experiments.","record s=sensitivity(model,lower,upper,options(method=\"sobol\",samples=4096,seed=42,threads=4));","Compiled scalar-real models, independent uniform coordinate ranges, deterministic matched samples and optional matched-row bootstrap. Estimates are not clipped. State assumptions and inspect variance/status. modelsensitivity adds explicit native ODE/map/PDE summaries with its own documented solver settings. See examples/statistics-and-signal-processing/global-sensitivity."}
        ,{"profilefit|fitbootstrap|multistartfit","Refit native models for profiles, bootstrap and multiple starts.","record r=profilefit(model,theta0,x,y,2,grid,options(objective=\"gaussian_known_variance\",noise_variance=0.04));","Existing native Ceres backend, scalar-real curve output, parametercoords first/x last. Noisevariance is explicit for likelihooddeviance; SSE profiles are descriptive. Bootstrap pairs/centeredresidual/circularblocks yields fitted-mean bands, with rank/failure masks. Completed-task checkpoints and shared CPU limits apply. See examples/inference-and-experiment-design/native-inference-and-refits."}
        ,{"symexpand|symcoeff|sympentdiff|sympentsubs|sympentnumeric|sympenttext|sympentcode","Expand exact ordered Pentarnion polynomials.","record e=symexpand(\"(p*q)*p\",options(pentarnions=\"p,q\",gamma=\"1/2\"));","Published normalized table, exact rational/radical coefficients and explicit central-real variables. No reassociation/cancellation assumptions. Numeric context must match recordgamma. Generated native source is inspectable and checked. Existing formal sym APIs are compatible. See examples/algebra-and-identities/exact-pentarnion-symbolics."}
        ,{"daesolve","Solve local index-one implicit systems with native IDAS.","record s=daesolve(residual,y0,yp0,options(algebraic=[0,1],initialization=\"consistent\"));","Residual inputs t,y,yp then fixedparameters; real/Pentarniongroups retain everycoordinate. Compiler AD forms the Newton Jacobian. Explicit mask and localrankcheck; no general indexreduction. Native events/resets restart consistently; saltation/adjoints are separate. See examples/differential-algebraic-equations/implicit-daes-and-hybrid-events."}
        ,{"mechanics","Simulate regular Newtonian, Lagrangian or Hamiltonian systems natively.","record s=mechanics(model,q0,second0,options(form=\"hamiltonian\",method=\"midpoint\"));","Secondinput is velocity for Newton/L, momentum for H. Positive diagonal Newtonmasses; position-only Verlet; generated regular Euler-Lagrange AD2; canonical H gradient/analytic-Hessian midpoint. Reject singular/method-incompatible cases. No automatic constraints/units claim. See examples/geometry-and-physical-models/native-mechanics."}
        ,{"ndarray|complexarray|pentarray|ndinfo|ndvalues|ndget|ndset|ndreshape|ndpermute|ndslice","Construct and index versioned N-D arrays and fields.","record A=ndarray(values,[2,3,4]); record entry=ndget(A,[1,2,3]);","Immutable records, up to8axes, column-major order, explicit1/2/5realcoordinatekind. ndget returns a one-element NDrecord; ndvalues exposes coordinates. Preserve one-based indexing and named physicalaxes. Existing2D operators remain compatible; use nd*operations for NDrecords. See examples/linear-algebra-and-tensors/multidimensional-fields."}
        ,{"ndadd|ndsub|ndmul|nddiv|ndmatmul|ndconj|ndabs|ndreal|ndimag|ndcoeff|ndfft|ndifft|ndinterp|ndmap|ndplot","Operate on native real/complex/Pentarnion N-D fields.","record F=ndfft(A,1); record B=ndmap(A,native_function);","Broadcast aligns axes fromaxis1; non-singleton physicalmetadata must match. ndmatmul currentlyrank2. ArbitrarysupportedFFTlengths use nativeBluestein/radix2; Fouriercomplexunit is distinct fromalgebrai. Extract Pentarnioncoefficients first. Transformedaxes refuse physicalplot/interp. ndmap uses cachednative scalarcallbacks/sharedCPUbudget."}
        ,{"hold|legend|plotstyle|xlim|ylim|zlim|axis|linkaxes|exportgraphics","Configure publication plots and physical image dimensions.","hold(\"on\"); legend(\"data\",\"model\"); xlim([0,10]); exportgraphics(\"figure.png\",options(width_cm=16,height_cm=10,layout=\"compact\"));","Compact layout removes excess white space between PNG subplots while preserving plotted pixels and DPI. The PNG can be smaller than the requested render size. Default layout keeps the full canvas. Studio exports PNG/JPEG/SVG/PDF and supports custom tile spans. See F142 and examples/visualization/publication-plots."}
        ,{"animatefield|animationframe|playanimation|exportframes|exportvideo","Play retained field samples and save selected frames/video.","animatefield(field,options(component=0,fps=15)); record v=exportvideo(field,\"field.avi\",options(fps=15,max_frames=120));","No simulation runs on the GUI thread. Component0..4, fixed colorscale, explicit frame/range/resolution/disk budgets. PNGframes and nativeuncompressedAVI are opt-in; AVIislarge and fixed displayFPS is distinct fromphysicalsampletimes. Choose .avi for uncompressed video or .mp4 for H.264 on supported hosts. Use font_family, font_size, title, xlabel, ylabel or zlabel for figure typography. See examples/visualization/field-animation."}
        ,{"graph|digraph|graphinfo|graphcomponents|components|shortestpath|spanningtree|toposort|centrality|graphlaplacian|graphadjacency|graphlayout|graphcycle|plotgraph","Use native directed/undirected weighted graphs.","record G=graph([1,2;2,3],options(n=4)); record path=shortestpath(G,1,3);","Stableone-basednode/edgeIDs, explicitweight/negativecycle semantics and bounded nativealgorithms. graphcomponents is unambiguous; optionalcomponentsalias remains shadowable by existingarrayvariables. WholePentarnions are not orderedpathcosts. See examples/graphs-and-networks/graph-theory."}
        ,{"provenance|researchrecord","Capture automatic scientific identity separately from execution metadata.","record r=researchrecord(\"experiment\",data,settings); saveanalysis(\"result.json\",r);","Records include source/import/native/backend hashes, algebra/gamma/language/precision; paths/thread/timing metadata are separate. Typed data-only persistence remains atomic; hashes are integrityevidence, not signatures. Existing analysisrecordv1 remains compatible. See specs/research_frontier_v0_2.txt."}
        ,{"pdeensemble|pdeensemble2|pderun|pdeparams|pdesettings|pdereplay","Run and replay independent native PDE experiments.",R"(record b=pdeensemble(reaction,x,initial_rows,options(threads=4,retain=[1])); record f=pderun(b,1);)","Paired broadcasts or explicit Cartesian catalogues, cached reactions, immutable per-run gamma and shared outer workers. Raw real coefficients prevent context relabelling. Selected full fields and completed-task checkpoint/replay are bounded. See examples/pdes-and-finite-elements/parallel-pde-experiments."}
        ,{"meshplane|meshsphere|meshcylinder|meshcircle|paramesh|trimesh|meshinfo|meshtransform|meshrefine|meshplot|meshread|meshwrite|lineplane|raysphere","Construct, inspect and display real surface geometry.",R"(record S=meshsphere(1,options(refinements=2)); meshplot(S);)","Tagged triangular meshes retain2..5 real coordinates. Native parametric embeddings preserve all Pentarnion coefficients. Explicit Euclidean geometry, projected plots, strict data-only mesh files and real intersections. See examples/geometry-and-physical-models/real-geometry."}
        ,{"dform|formfield|wedge|exteriord|hodge|laplacebeltrami","Evaluate real oriented differential forms and chart operators.",R"(record a=dform(2,1,[1,0],options(metric=[4,0;0,9])); record b=hodge(a);)","Explicit real SPD metric/orientation, increasing-index form coefficients, native analytic coefficient jets and checked degree/domain limits. Derivatives unavailable from retained jets fail. See examples/geometry-and-physical-models/differential-forms."}
        ,{"surfaceheat|surfacecoeff","Solve diffusion/reaction on tagged real surface meshes.",R"(record s=surfaceheat(mesh,initial,options(t1=.1,time_step=.001,threads=4)); matrix c=surfacecoeff(s,0);)","Consistent P1 mass, implicit diffusion/explicit native reaction, all five field coefficients and deterministic shared-budget assembly. Sparse factor/solve calls remain serial and reused. See examples/pdes-and-finite-elements/surface-diffusion."}
        ,{"graphsparse|graphgen|savegraphlayout|loadgraphlayout","Create sparse graph operators, seeded generators and reproducible layouts.",R"(record G=graphgen("path",8); record L=graphsparse(G,options(kind="laplacian"));)","Canonical CSC without dense staging. Stable IDs and explicit directed orientation; interactive graph views use the existing figure canvas. Layout import validates topology/labels/weights before applying. See examples/graphs-and-networks/interactive-graphs."}
        ,{"networksolve|networkcoeff","Integrate coupled native real/Pentarnion node dynamics.",R"(record s=networksolve(local_model,G,initial_rows,options(t1=1,threads=4)); matrix node=networkcoeff(s,1,1);)","One native cached local ODE body, all coordinates retained, real incoming-edge diffusion and shared CPU limits. Coefficients and Euclidean synchronization have explicit layouts. Inspect method/stats and refine time steps. See examples/graphs-and-networks/native-networks."}
        ,{"verifyexperiment|verifyrun","Recheck selected ODE candidates using native longer/tighter tiers.",R"(record v=verifyexperiment(model,experiment,[1,3],options(horizons=[20,40],lyapunov=1));)","Preserve original IDs and inputs. Optional tangent, recurrence and autonomous shooting diagnostics provide finite-time evidence. verifyrun replays one evidence row. See specs/verification_v0_2.txt."}
        ,{"newcandidaterun|exportodecandidate","Save a verified six-word Pentarnion ODE case and its plots.",R"(string folder=newcandidaterun("results"); string model_path=exportodecandidate(model,evidence,2,1,folder,"flat",options(width=920,height=620,trajectory_samples=48000));)","The optional flat layout saves the numbered .p script, validation JSON, time-series PNG and 3D trajectory PNG together in the run folder and returns the script path. Plot options after flat enable lossless PNG compression and set both plots' pixel dimensions. trajectory_samples sets the number of samples across the full replay interval. The 3D trajectory uses the post-transient samples. Omitting flat creates a candidate subfolder and returns its path. See specs/ordered_ode_candidate_exports_v0_2.txt."}
        ,{"modelsensitivity","Analyze sensitivity of native ODE, map and PDE summaries.",R"(record r=modelsensitivity(model,[0],[1],options(initial=[0],parameters=options(rate=0.0),method="morris",samples=4));)","Compiled native solvers on the shared pool; explicit flat parameter coordinates, runtime initial/solver data, independent-uniform Morris/Sobol samples and buffer forecasts. No failed-solve imputation. Discrete sampled summaries require refinement. See examples/statistics-and-signal-processing/solver-summary-sensitivity."}
        ,{"constrainedmechanics","Integrate regular holonomic mechanics with native SHAKE/RATTLE.",R"(record s=constrainedmechanics(@potential,@constraints,q0,v0,options(method="rattle",mass=1));)","Constant real SPD mass, autonomous separable potential/constraints, compiler-generated gradients/Hessians, explicit initial reject/project policy and sampled constraint/energy/multiplier diagnostics. No generic index reduction or nonholonomic formulation. See examples/geometry-and-physical-models/constrained-mechanics."}
        ,{"quantity|unitconvert|unitadd|unitsub|unitmul|unitdiv|unitpow|unitvalues|unitcompatible|unitinfo","Use explicit real SI quantities and dimensional checks.",R"(record distance=quantity([100,200],"cm"); record metres=unitconvert(distance,"m"); matrix values=unitvalues(metres);)","Seven bounded integer SI dimensions; elementwise equal shapes/scalar expansion. Add/convert require compatible dimensions. Native numeric/AD operators never strip records implicitly. Affine temperatures and whole-Pentarnion quantities reject. See specs/physical_quantities_v0_2.txt."}

        ,{"hybridsolve|hybridval|hybridadjoint","Solve native hybrid events with explicit sensitivities and terminal adjoints.",R"(record s=hybridsolve(model,@event,@reset,initial,options(...));)","One scalar transverse event and native reset/RHS/terminal objective; fixed-time saltation differs from moving-event derivatives. Epoch interpolation never crosses jumps. Cold compilation is excluded from numerical timing. See specs/hybrid_saltation_v0_2.txt and examples/differential-algebraic-equations/hybrid-event-sensitivities."}
        ,{"robin","Include a positive Robin trace in a certified tetrahedral energy bound.",
            R"HELP(record info=femsolve3_certified(V,T,options(boundary=tags,dirichlet_groups=groups,
    reaction_affine=[1,1,0,0],forcing_polynomial=load,physical_flux=flux,robin=[72,2,2]));)HELP",
            "Each Robin row is group, positive coefficient and constant load. The tagged triangular faces must be exactly axis aligned. The bound includes the checked Robin trace residual. See docs/certified-robin-tetrahedra.md."}
        ,{"femsolve3_darcy","Solve the mixed tetrahedral Darcy model in RT0 flux and P0 pressure spaces.",R"HELP(record f=femsolve3_darcy(vertices,tetrahedra,@source,options(dirichlet_groups=1));)HELP","Use a positive scalar diffusion coefficient, constant Dirichlet pressure or constant outward Neumann flux and a source callback. A face DOF uses the normal in ascending vertex ID order. The result gives pressure, flux coefficients, oriented face integrals and local source residuals. See docs/mixed-tetrahedral-darcy.md."}
        ,{"femsolve3_certified","Solve 3D reaction–diffusion with constant scalar or polynomial tensor diffusion and a rigorous P2 or P3 energy bound.",R"HELP(record s=femsolve3_certified(vertices,tetrahedra,options(equilibrated_flux=flux,tolerance=1e-3));)HELP","Uses conforming H1 tetrahedra with full or mixed Dirichlet and Neumann conditions. Set order=3 for the equispaced cubic space. Use reaction_affine and an independent forcing_polynomial for a positive affine reaction law. Set rt0_flux=1 with a physical_flux in that mode to reconstruct and verify a Raviart–Thomas flux. See docs/certified-cubic-reaction-fem.md. Supply a constant dirichlet or dirichlet_lift rows [degree_x,degree_y,degree_z,g] of total degree at most two. With a lift, correction_dof_values and dirichlet_lift define the exact certified field, and dof_values gives its rounded preview. Mixed constant boundary data use dirichlet_groups and neumann_flux and require exact face-wise agreement between the outward flux and the supplied polynomial witness. Flux rows are [degree_x,degree_y,degree_z,tau_x,tau_y,tau_z], of total degree at most three. For positive reaction also supply equilibrated_state rows [degree_x,degree_y,degree_z,q], of total degree at most four. The source is -div(A*tau)+reaction*q with scalar diffusion A or a tensor. Supply diffusion_affine as four scalar coefficients or a 4-by-6 table with affine rows (1,x,y,z) and symmetric columns (xx,yy,zz,xy,xz,yz). The affine tensor must be exactly positive definite at every mesh vertex. Use diffusion_quadratic with ten scalar coefficients or a 10-by-6 table for 1, x, y, z, x^2, y^2, z^2, xy, xz, yz. Every exact Bernstein control tensor on a tetrahedron must be positive definite. For pure Neumann Poisson set dirichlet_groups=0 and neumann_gauge=1. The energy bound is modulo one constant per component. Use physical_flux instead of equilibrated_flux to supply J of total degree at most five directly. Optional forcing_polynomial verifies the declared load exactly against either witness. Read has_certified_bound, certified_energy_bound and adaptive_status. See specs/certified_tetra_fem_v0_2.txt and examples/pdes-and-finite-elements/certified-physical-flux-fem."}
        ,{"femsolve3","Solve a scalar elliptic PDE on a hexahedral or unstructured tetrahedral 3D mesh.",R"HELP(native function real load3(real x,real y,real z) { return 1.0; }
record volume=femsolve3([4,4,4],@load3,options(order=1));
display(volume.dofs);)HELP","Solves -d*Laplacian(u)+r*u=f using MFEM H1 elements of order 1 to 3. The default domain is the unit cube. Use lower and upper for three-coordinate corners, positive constant diffusion, nonnegative reaction and an optional Dirichlet callback applied to all faces. Use femsolve3(vertices,tetrahedra,@forcing,options(...)) for an unstructured mesh with one-based connectivity. Boundary rows [v1,v2,v3,group] tag exterior triangles. Use dirichlet_groups for essential boundary groups and neumann_flux rows [group,flux] for constant outward flux. Both routes return full 3D DOFs, connectivity, residuals and an optional numerical L2 error. Add adaptive_tolerance for residual-driven conforming P1 tetrahedral refinement. Read adaptive_status and adaptive_history for the stopping outcome and completed stages."}
        ,{"femsolve|femplot","Solve bounded real elliptic equations with native MFEM H1 elements.",R"(record s=femsolve(mesh,@forcing,options(order=4)); femplot(s);)","Tagged real R2 triangles, orders1..4, positive diffusion/nonnegative reaction and anchored boundary components. Authoritative high-order DOFs and sampled display mesh remain separate. Inspect actual residual/converged/error fields. Serialized execution shares Studio's CPU budget. See examples/pdes-and-finite-elements/high-order-finite-elements."}
        ,{"refinebifurcation","Refine native fold, Hopf and period-doubling numerical candidates.",R"(record b=refinebifurcation(model,initial,options(kind="hopf",parameter="mu",parameters=options(mu=0)));)","Augmented equations preserve full state/parameter coordinates. Native AD2 equilibrium correctors and explicit centered-difference native-flow flip correctors have distinct reported semantics. Simple-mode/transversality/refinement checks do not establish cubic criticality or a certified bifurcation. See examples/dynamics-and-bifurcations/bifurcation-point-refinement."}
        ,{"saveexperiment|loadexperiment|experimentinfo|experimentsource","Save and inspect typed data with exact source snapshots.",R"(saveexperiment("run.json",result); record info=experimentinfo("run.json");)","Versioned data-only bundles validate hashes, templates and algebra context; loading never executes source. Current invocation/import bytes are included; prior console history and external artifact payloads are not. Artifact manifests use physically jailed project paths. See examples/research-tools-and-studio/experiment-bundles."}
        ,{"thirdderivative","Evaluate an analytic native third derivative in three directions.",R"(record d=thirdderivative(@objective,[1,2],[1,0],[0,1],[1,1]);)","Returns values and D3f[u,v,w] from one cached hyperdual3 evaluation. Directions cover complete active real coordinates, including all five coefficients per Pentarnion. Explicit groups are preserved; no full tensor or finite-difference mode. Existing first/second derivatives remain compatible. See examples/symbolic-calculus-and-series/native-third-derivatives."}
    };return data;
}
inline std::string lower(std::string_view text){std::string out(text);for(char&c:out)if(c>='A'&&c<='Z')c+=('a'-'A');return out;}
inline bool alias(std::string_view names,std::string_view topic){std::string key="|"+std::string(names)+"|";return key.find("|"+std::string(topic)+"|")!=std::string::npos;}
inline std::optional<std::string> lookup(std::string_view topic) {
    const auto key=lower(topic);
    if(key=="topics") {std::string out="HELP TOPICS - use help name or lookfor words\n";for(const auto& e:entries())out+=std::string(e.names)+" - "+std::string(e.summary)+"\n";return out;}
    for(const auto& e:entries())if(alias(e.names,key))return std::string(topic)+" - "+std::string(e.summary)+"\nSyntax: "+std::string(e.usage)+"\n"+std::string(e.details)+"\nSee also: help topics; lookfor \"words\"; language.txt.";
    return {};
}
inline std::string search(std::string_view query) {
    const auto key=lower(query);std::string out="LOOKFOR "+std::string(query)+"\n";std::size_t hits=0;
    for(const auto& e:entries())if(lower(std::string(e.names)+" "+std::string(e.summary)+" "+std::string(e.details)).find(key)!=std::string::npos){out+=std::string(e.names)+" - "+std::string(e.summary)+"\n";++hits;}
    if(!hits)out+="No matching topics. Use help topics for the complete catalogue.";
    return out;
}
}
