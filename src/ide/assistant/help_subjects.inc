 {"PENTA-ml-tree","Ordered Mathematical Expressions","Built-in ML tree guide",QStringLiteral(R"HELP(
Use mltreeplan to validate ordered, one-based expression trees. It supplies structural tensor fields without verifier labels for held-out candidates. Use mlpagematmul for batched matrix multiplication in your own .p encoder. Run examples/machine-learning/ml-expression-tree-ranker/ordered-identity-ranker.p for training, model reload, scoring and a matched comparison with a symbolic baseline.

The native verifier independently checks each exact ordered algebra claim. See docs/ml-expression-tree-ranker.md for the corpus, basis witness and ranking policy.
)HELP")},
 {"PENTA-lean-proof","Lean Proof Checking","Built-in proof replay guide",QStringLiteral(R"HELP(
Inspect the private checker with lean_info(). Export a readable theorem with lean_export(evidence,destination), or run lean_check(evidence) and inspect the expected statement, polarity, axiom audit and diagnostic.

The Lean checker accepts the supported cubic, multilinear ordered evidence for Hamilton quaternions and Pentarnions at gamma 1 independently of the optional ML toolbox. See examples/algebra-and-identities/lean-ordered-evidence and docs/lean-ordered-evidence.md.
)HELP")},
 {"PENTA-ml","Machine Learning","Built-in ML toolbox guide",QStringLiteral(R"HELP(
Create device-resident tensors with `mltensor`. The optional toolbox supports CPU execution and NVIDIA GPUs through CUDA. Use `mldevices()` to discover available devices and `mlinfo(t)` to inspect a tensor. An explicit CUDA device must be available. Device selection with `"auto"` uses an available CUDA device or CPU.

Example
Multiply two real matrices and bring the result back to the Studio workspace. The displayed result is `[4;10]`.

```p
mltensor A=mltensor([1,2;3,4],options(device="cpu"));
mltensor x=mltensor([2;1],options(device="cpu"));
matrix y=mlhost(mlmatmul(A,x));
display(y);
```

Notes
Matching dtypes and devices are required for binary operations. Matrix multiplication accepts rank-two real floating operands. Supported algebra entries retain basis order and identity in coefficient-space operations. This toolbox provides tensor operations, including broadcasting, reshaping and reductions.

Related topics
`mltensor`, `mldevices`, `mlinfo`, `mlmatmul`, `mlhost`

See examples/machine-learning/ml-tensors/tensor-devices.p, specs/optional_ml_tensors_v0_2.txt and docs/ml-tensors.md.

Train models with mlbuild, mlvaluegrad, mlstep and mlfit. Open Differentiable algebra models for ordered products and coordinate losses. Start with examples/machine-learning/ml-training/affine-regression.p or examples/machine-learning/ml-training/nonlinear-custom-loss.p, and use docs/ml-training.md for callback, job and replay details.
)HELP")},
 {"PENTA-ml-algebra","Differentiable Algebra Models","Built-in ordered algebra training guide",QStringLiteral(R"HELP(
Use `mlalgmul(x,y)` for ordered multiplication of compatible resident algebra tensors. It uses the registered Studio structure constants and preserves each pair of parentheses. `mlcoords(x)` keeps the result resident and exposes the last basis-coordinate axis for a differentiable loss. `mlhost` reads a numerical value into Studio.

Example
Fit a bracketing parameter in a five-dimensional Pentarnion field. Save this function and open examples/machine-learning/ml-differentiable-algebra/bracket-field-fit.p for the synthetic targets, model bindings, fit and checkpoint reload.

```p
function mltensor bracket_field(mltensor x,mltensor a,mltensor theta) {
    mltensor left=mlalgmul(mlalgmul(a,x),x);
    mltensor right=mlalgmul(a,mlalgmul(x,x));
    return right+mlscale(theta,left-right);
}
```

Notes
Load the sample axis with a typed array such as tensor<pentarnion,6>. In a model binding, use mlinput_like for x, mlconstant for a, and mlparameter for the rank-zero floating tensor theta. Set options(loss="coordinate_mse") in mlfit to average the squared differences across every sample and coordinate. This arithmetic returns a floating approximation and uses an ordinary coordinate pairing.

At gamma=1, a=i and x=j, the first grouping gives (k-ell)/2 and the second gives -i. The gradient of the i-coordinate with respect to theta is 1. The quaternion and octonion controls have zero gradient because the two products agree when the repeated argument is on the right.

Related topics
`mlalgmul`, `mlcoords`, `mlwrap`, `coordinate_mse`, `mlvaluegrad`

See docs/ml-differentiable-algebra.md and examples/machine-learning/ml-differentiable-algebra/right-alternative-controls.p.
)HELP")},
 {"PENTA-elementary-slices","Trigonometric and Hyperbolic Functions","Built-in language guide",QStringLiteral(R"HELP(
The 24 unary trigonometric and hyperbolic functions accept real and complex numbers, built-in Pentarnions, Hamilton quaternions, and octonions. Trigonometric angles use radians.

- Trigonometric functions `sin`, `cos`, `tan`, `cot`, `sec`, `csc` and `asin`, `acos`, `atan`, `acot`, `asec`, `acsc`
- Hyperbolic functions `sinh`, `cosh`, `tanh`, `coth`, `sech`, `csch` and `asinh`, `acosh`, `atanh`, `acoth`, `asech`, `acsch`

For a nonreal algebra element, the real part and pure-part length give the complex input. The function evaluates on the principal complex branch, and its imaginary part follows the original pure direction. A real element whose inverse function requires a nonreal direction raises a domain error. Poles produce diagnostics. `atan2` takes two real arguments.

Try the [script](examples/symbolic-calculus-and-series/elementary-functions/one-element-trig.p) or [worksheet](examples/symbolic-calculus-and-series/elementary-functions/one-element-trig.pw) to compare the same slice across the four algebras. See language.txt L18 for domains and native callback rules.
)HELP")},
 {"PENTA-plot-grids","Plot Grids and Wireframe Surfaces","Built-in graphics guide",QStringLiteral(R"HELP(
2D plots show a major grid on the XY plane. 3D plots show grids on the XY, XZ and YZ faces behind the data. Grid lines follow the axis ticks. Use the Grid button in a subplot or call grid("on") or grid("off") in a script or worksheet. A style can set options(grid_visible=false).

Use `legend("Initial", "Exact", "Computed", options(location="eastoutside", columns=1))` for a vertical legend beside the axes. `columns=0` restores automatic layout. In `plotstyle`, `legend_columns` controls the same setting and `title_near_axes=true` brings a 2D title closer to the axes. An explicitly labeled mesh can appear after the curve and vector legend entries. Use `title("Kerr propagation ($\\rho={}$)", "Value", rho)` to insert a numeric value in a title. Axis labels and captions support the same `Value` property. Plot templates save legend columns and title spacing.

The automatic footer shows coordinate names. Pentarnion plots and plots drawn after using Pentarnion values in a run also show the algebra and its gamma value. Use plotstyle(options(context_visible=0)) to hide the footer in the selected subplot and its exports. Set context_visible=1 to show it again. This setting is included in plot templates.

Use surf(x,y,Z) for a filled surface and mesh(x,y,Z) for a height-coloured wireframe. Wireframe coordinates x and y can be sample vectors or matrices with the same shape as Z. With mesh(Z), the horizontal coordinates start at 1.

Try examples/visualization/publication-plots/mesh-and-axis-grids.p or the matching worksheet. Rotate the mesh and compare it with the adjacent 2D cross-section.
)HELP")},
 {"PENTA-interactive-controls-animation","Interactive Controls and Animation","Optional toolbox guide",QStringLiteral(R"HELP(
Use the same Studio commands in .p scripts and .pw worksheets. Run uicapabilities() to see which controls, player and export formats are available. This query leaves the module unloaded. The native module ID is interactive_controls_animation.

## First slider
Declare a typed variable. Create a panel with uipanel and add a uislider, uicheckbox or uidropdown. Use uibutton for a momentary action or to apply pending inputs. Register a named void callback with uion, then activate the controls with uishow. Each callback formal uses the name and type of its control key. Select release for one callback after a drag, or run to stage the setting until Run. Reopening a compatible saved worksheet restores the inline controls and displayed plot. The first control action reconstructs checked setup and runs the callback. Use Run to Cursor for setups that require imports or other operations outside the supported restore path.

## Customize the appearance
Set theme="studio" to use the desktop palette, theme="paper" for a light panel or theme="graphite" for a dark panel. Include accent="#147D75" for a custom accent and title="Octonion products" for a readable heading. Both .p and .pw use the same uipanel options.

```p
record panel=uipanel("octonions",41,options(theme="paper",
    accent="#147D75",title="Octonion products",placement="auto",persist=true));
```

Open [Octonion controls script](examples/visualization/interactive-controls-animation/octonion-controls.p) or [Octonion controls worksheet](examples/visualization/interactive-controls-animation/octonion-controls.pw). Change the product grouping and watch the e6 coefficient. In a worksheet, reopen to see saved control values and run the defining group to reconnect the bindings. Opening a worksheet executes no source.

## Play a saved trajectory
Set up one 3D view, then call moviecreate(figure,options(times=t,tracks=xyz,duration_seconds=500,fps=12,trail_time=8.5)). Each row of tracks holds one sample, with three coordinate columns per body. Optional reference_tracks supplies complete comparison paths. The desktop player builds the markers and highlighted trails at the selected time. Display duration is independent of the integration horizon. The last frame starts just before the reported total duration.

Open [PentarnionGravity500](examples/published-studies/PentarnionGravity500/project.pprj) and run either example for 6,000 logical frames. Use the duration control to replay the saved solve at another speed. Use uicapabilities().trajectory_movies to check availability. The 240-frame limit applies to captured figure recordings.

## Capture a changing figure
Use moviecreate and call moviecapture after updating all subplots. Set a 3D view with figcamera. Use movieplay, moviepause and movieseek to preview the recording on the desktop. Use movieexport with format="avi", format="mp4" or format="png" in a script, worksheet or headless run. For MP4, use the .mp4 filename extension and even frame dimensions. On Windows, MP4 uses the native H.264 encoder when available. Configure fonts and plot appearance with plotstyle before moviecapture. With the vector plot module, the player and exports reuse the same typeset fonts and captured subplot layout. A 24-frame movie at 12 fps plays for two seconds. Check uicapabilities().mp4 before requesting MP4.

Open the [Wave movie script](examples/visualization/interactive-controls-animation/wave-movie.p) or the [Wave movie worksheet](examples/visualization/interactive-controls-animation/wave-movie.pw) for a surface and synchronized section. The [toolbox guide](docs/interactive-controls-animation.md) gives full signatures and examples. Saved PDE field animation remains available through animatefield, exportframes and exportvideo.
)HELP")},
 {"PENTA-research","Advanced Research","Built-in research guide",QStringLiteral(R"HELP(
Browse the A–F guides to choose a method, run a small worked example and interpret its evidence. The guides cover exact and multiprecision calculation, algebraic classification, differential structure, validated dynamics, geometry and inference, and extended solvers.

Getting started
Begin with the guide that matches your mathematical problem. Use its command references for input types and its worked examples to check the assumptions and output. Search Help by operation name or press F1 on a command in the editor.

Notes
Read the supported inputs, retained conditions and evidence before using a result. An unresolved branch or parameter region is an open part of the computation. A numerical refinement result and a mathematical certificate answer different questions.
See docs/pre-ml-catalogue-implementation.md for the detailed catalogue and limits.
)HELP")},
 {"PENTA-stage-a","Stage A · Exact and multiprecision foundations","Built-in research guide",QStringLiteral(R"HELP(
Use exact integers, rationals, algebraic coefficients and typed tensors for algebraic calculations. Use multiprecision point values and numerical methods when accuracy requires more digits than binary64. Available methods include multiprecision ODEs, sparse linear solves, matrix functions and precision tensor contractions.

Example
Evaluate the first phi function of a nilpotent matrix at 60 digits. Its diagonal entries are 1 and the upper-right entry is 1/2.

```p
record phi=mpmatrixfun(symexactmatrix("[0,1;0,0]"),"phi1",60);
mathdisplay(phi.value);
```

Notes
Enter exact source data as exact values or strings. Matrix functions have documented precision, size and real-block limits. Guard-precision agreement is numerical evidence. Check the operation's status and conditions before using its value.

Related topics
`mpmatrixfun`, `mpodesolve`, `mpsparsecg`, `tensor_contract`

See examples/linear-algebra-and-tensors/entire-matrix-functions-and-derivatives/differentiate-phi-and-trigonometric-matrices.pw.
)HELP")},
 {"PENTA-stage-b","Stage B · Algebraic classification","Built-in research guide",QStringLiteral(R"HELP(
Work with exact polynomial ideals, regular chains, algebra isomorphisms and real parameter classifications. Start by identifying the coefficient field, variables and parameter domain. Changing the field can change which factors or components are present.

Example
Write an ideal with a quadratic triangular relation and a repeated parameter factor. The primary decomposition preserves that multiplicity.

```p
syms x t real;
record parts=sympoly("shape_primary_decomposition",
    [x-t^2;(t-1)^2*(t+2)],[x;t]);
mathdisplay(parts.value);
```

Notes
Shape decomposition requires a verified parameter coordinate, supplied last. For broader ideals, consult `regular_chains` or `ideal_decompose` and check the completeness evidence before treating the returned components as exhaustive. Check domain conditions before reading a parameter classification.

Related topics
`shape_primary_decomposition`, `regular_chains`, `ideal_decompose`

See examples/symbolic-polynomials-and-ideals/exact-shape-primary-decomposition/exact-shape-primary-decomposition.pw.
)HELP")},
 {"PENTA-stage-c","Stage C · Differential structure and special functions","Built-in research guide",QStringLiteral(R"HELP(
Work with exact differential models, differential-algebraic constraints, series, special functions and differential operators. Keep the independent variable, coefficient domain and point or branch restrictions with the result.

Example
Construct a differential operator for products of solutions to two first-order equations. Represent each input operator by a coefficient column from order zero upward.

```p
syms x real;
symbolic_matrix a=symexact([-1;1]);
symbolic_matrix b=[-1;x];
record product=sympoly("operator_closure",a,x,
    options(right=b,operation="product"));
mathdisplay(product.value);
```

Notes
Input leading coefficients determine where the annihilator applies. For factorization and singular continuation, inspect the returned conditions and verified branches. A result can leave branches unresolved outside its supported class.

Related topics
`operator_closure`, `operator_factor`, `ramified_series`, `symode`

See examples/symbolic-calculus-and-series/fuchsian-singular-connections/certify-frobenius-connection.pw.
)HELP")},
 {"PENTA-stage-d","Stage D · Validated dynamics and certificates","Built-in research guide",QStringLiteral(R"HELP(
Use validated flows and return maps, regional orbit certificates, bifurcation analysis, multiprecision boundary-value solvers and exact stability checks. A certificate supplies a conclusion on its stated domain and assumptions.

Example
Search two diagonal quadratic weights for the scalar field \(-x+x^3\) near the origin.

```p
syms x real;
record proof=sympoly("search_diagonal_lyapunov",-x+x^3,x,
    options(weights=symexactmatrix("[1/2;1]"),equilibrium=0,
    lower=symexact("-1/2"),upper=symexact("1/2"),level="1/8",
    positive_margin=1,decrease_margin="3/2"));
display(proof.outcome);
```

Notes
An exhausted search leaves the question unresolved. Orbit exclusion covers the checked state and period ranges. Numerical branch continuation provides different evidence from an exact or interval certificate.

Related topics
`search_diagonal_lyapunov`, `certify_linear_flow`, `certify_generalized_hopf`, `verify_affine_sdp`

See examples/validated-dynamics/diagonal-regional-lyapunov-search/finite-weight-certificates.pw.
)HELP")},
 {"PENTA-stage-e","Stage E · Geometry, inference and physical modelling","Built-in research guide",QStringLiteral(R"HELP(
Use exact geometry and variational workflows to model coordinates, constraints and physical scales. Use experiment design to compare initial conditions, inputs or observation schedules, and Bayesian samplers to estimate posterior uncertainty.

Example
Compute the connection for a two-dimensional polar metric and evaluate the transport generator along the given path.

```p
syms x y t real;
symbolic_matrix g=[1,0;0,x^2];
record geometry=sympoly("metric_geometry",g,[x;y],
    options(path=[t;0],parameter=t));
mathdisplay(geometry.transport_generator);
```

Notes
Use a nondegenerate metric domain, for example \(t>0\) on the displayed path. Check the assumptions on a sensitivity, design or statistical model before using its results. Bayesian sample summaries retain Monte Carlo uncertainty.

Related topics
`metric_geometry`, `geodesic_field`, `bayes_trajectory_design`, `bayes_hmc`

See examples/geometry-and-physical-models/exact-metric-transport/change-charts-and-transport.pw and examples/inference-and-experiment-design/hamiltonian-bayesian-inference/sample-correlated-hierarchical-posterior.pw.
)HELP")},
 {"PENTA-stage-f","Stage F · Extended solvers and scale","Built-in research guide",QStringLiteral(R"HELP(
Explore retarded and neutral delays, stochastic integration, certified three-dimensional finite elements and structure-preserving PDE reduction. These workflows report their supported domains and the numerical or certified evidence used.

Example
Discretize a one-dimensional diffusion model with coefficient \(1+x^2\). The reduced model preserves discrete dissipation and the supplied input and output port pairing.

```p
syms x real;
record model=pde_discretize(x,linspace(0,1,33),
    options(diffusion=1+x^2,source=x));
record reduced=pde_krylov_reduce(model,model.load,4,
    options(preserve_mean=1));
display(reduced.stiffness);
```

Notes
Delay certificates apply on verified causal slabs. A finite-element energy bound depends on the verified residual, mesh and boundary conditions. Read the returned evidence when a calculation reports partial coverage.

Related topics
`ddesolve_state`, `certify_neutral_delay`, `femsolve3_certified`, `pde_discretize`, `pde_krylov_reduce`

See specs/certified_tetra_fem_v0_2.txt and examples/pdes-and-finite-elements/certified-cubic-reaction-fem/verify-cubic-reaction-and-flux.pw.
)HELP")},
 {"PENTA-core-programming","Core Programming","Studio language guide",QStringLiteral(R"HELP(
Learn the .p language through small checked programs. Start with variables and assignments, then use conditions, loops, functions, imports, typed data structures, value classes, exception handling and filesystem operations. The same interpreted commands can run in scripts, worksheet code groups and the Command Window, subject to their execution context.

Start with examples/core-programming/first-project, examples/core-programming/language-tools and examples/core-programming/data-structures. The Examples tree also groups projects by subject. Open a lesson or example to read it. Choose Run explicitly to execute a program.

Use `native function` to compile checked Pentarnion functions. Use `import extension` to call packaged C or C++ functions with a typed manifest.
)HELP")},
 {"PENTA-core-values","Variables, types and indexing","language.txt · L34/L35/L39",QStringLiteral(R"HELP(
Declare a variable using its type and name, then assign another value of the same compatible type. Use `integer` for exact machine integers, `real` for ordinary floating-point numbers, `boolean` for true/false and `string` for text. `matrix` holds numerical values. `record` holds named fields and `tuple` retains values in order.

Example
```p
integer count=3;
real step=0.5;
boolean ready=true;
string label="Samples";
matrix samples=[1,2,3];
record settings=options(step=step,ready=ready);
display(label,count,samples(2),settings.step);
```

Script statements end in semicolons. Matrix indices are one-based, and a range such as `1:3` includes both endpoints. Use `display` to print results, `who` to list values and `whos` to inspect their types and shapes.

See examples/core-programming/language-foundations and examples/core-programming/array-shapes.
)HELP")},
 {"PENTA-core-control-flow","Conditions and loops","language.txt · L35",QStringLiteral(R"HELP(
Use `if`, `else`, `for` and `while` with braces. Conditions are scalar booleans or real scalars. `for` reads a finite range or a real vector. `continue` skips the rest of the current loop iteration. `break` leaves the nearest loop.

Example
```p
integer total=0;
for(n=1:4){
    if(n==2){continue;}
    total=total+n;
}
while(total<10){total=total+1;}
assert(total==10);
```

New declarations in a block are local to that block. Assignment to an existing outer variable changes its value. Long loops remain subject to Studio's operation and cancellation limits.

See examples/core-programming/language-tools for more control flow and examples/core-programming/command-window-input for explicit prompts.
)HELP")},
 {"PENTA-core-functions","Functions, callbacks and imports","language.txt · L35/L39/L40",QStringLiteral(R"HELP(
Define a `function` before calling it. Parameters and return values have declared types, and each call has its own local variables. Pass `callback` handles such as `@square` where a documented operation accepts one.

Example
```p
function real square(real x){return x*x;}
display(square(3.0));
```

To share functions across files, place the helper next to the caller. For example, with a `square` function in helpers.p, write `import "helpers.p" as tools;` then call `tools.square(3.0)`. Check validates the import tree without running it. On Run, the imported module has its own scope and the caller uses its namespace explicitly.

See examples/core-programming/language-foundations for a runnable project with a helper module.

For a function that accepts a typed collection, declare a default constructed from literals. For example, `function integer count_values(record values=sequence("list",0)){return seq_size(values);}` takes a sequence with an integer prototype.
)HELP")},
 {"PENTA-core-exceptions","Exception handling","Core Programming · Language 0.2",QStringLiteral(R"HELP(
Use `try` to protect a block and `catch (error problem)` to handle a runtime failure. An error contains `code`, `message`, `source`, `line` and `column`. The binding named in the catch is local to its block.

```p
try {
    throw error("InvalidFrequency", "Angular frequency must be positive.");
} catch (error problem) {
    display(problem.code, problem.message);
}
```

Use `throw error(code, message);` or throw an existing error value. Use `throw;` inside a catch block to propagate the original diagnostic and stack. Static errors, cancellation and exhausted execution limits are handled outside the catch. Work completed before an error, including a successful file write, keeps its effects.

For a recoverable failure in a numerical pipeline, catch the error at the point where the caller can decide what to do. Open `examples/core-programming/exception-handling/project.pprj` and run `exceptions.p`.
)HELP")},
 {"PENTA-core-filesystem","Files and folders","Core Programming · Typed paths and filesystem I/O",QStringLiteral(R"HELP(
Use `path` for a file or folder location and the `fs` namespace for operations on disk. Relative paths use the project directory, or the script directory when a project is unavailable. Path methods `join`, `parent`, `name`, `stem`, `extension`, `is_absolute` and `text` are also available on a path constructed with `fs.path("notes.txt")`. Use `.text()` when passing a path to a data or export command that expects a string.

```p
path output = fs.project_root().join("results");
fs.create_directory(output);
path report = output.join("summary.txt");
fs.write_text(report, "Run complete.", true);
display(fs.read_text(report));
```

| Operation | Syntax |
| --- | --- |
| Resolve a path | `fs.absolute(p)` or `fs.canonical(p)` |
| Inspect a path | `fs.exists(p)`, `fs.is_file(p)`, `fs.is_directory(p)` or `fs.stat(p)` |
| List paths | `fs.list(p[,recursive])`, then `seq_size` or `seq_get` on the result |
| Create a folder | `fs.create_directory(p[,parents])` |
| Read or write UTF-8 text | `fs.read_text(p)`, `fs.write_text(p,text[,overwrite])`, `fs.append_text(p,text)` |
| Read or write binary data | `fs.read_bytes(p)`, `fs.read_bytes(p,offset,count)`, `fs.write_bytes(p,bytes[,overwrite])`, `fs.append_bytes(p,bytes)` |
| Copy, move or remove | `fs.copy(from,to[,recursive[,overwrite]])`, `fs.move(from,to[,overwrite])`, `fs.remove(p[,recursive])` |

Inspect `fs.stat(p)` for `kind`, `size` and `modified_unix_seconds`. A byte range starts at offset zero and uses a count up to the byte-buffer capacity. Use `bytes_hex` and `bytes_from_hex` to inspect and build small buffers. File replacement and recursive deletion require their corresponding Boolean flags. Operations act on the supplied destination path. A recursive operation skips traversal into symbolic links.

Open `examples/core-programming/file-and-folder-operations/project.pprj` and run `files-and-folders.p`.
)HELP")},
 {"PENTA-core-text","Strings and text processing","Core Programming · Unicode text",QStringLiteral(R"HELP(
Use the `text` namespace to scan, edit, or build immutable strings. Positions start at one and count Unicode scalar values. `text.slice(s,first,last)` includes both endpoints. `text.codepoint(s,index)` returns an integer. `text.from_codepoint(n)` constructs a string from one Unicode scalar.

```p
string word = "π = 2.5";
assert(text.slice(word, 1, 1) == "π");
real value = text.parse_real(text.slice(word, 5, 7));
assert(value == 2.5);
display(text.concat("Value = ", text.format_real(value)));
```

| Operation | Commands |
| --- | --- |
| Locate literal text | `text.find(s,needle[,first])` returns 0 when absent. Use `text.contains`, `text.starts_with` and `text.ends_with` for Boolean tests. |
| Build and edit | `text.concat(parts...)`, `text.replace(s,needle,replacement[,limit])`, `text.split(s,separator[,max_parts])` and `text.join(parts,separator)`. |
| Unicode text | `text.trim(s)`, `text.lower(s)`, `text.upper(s)` and `text.casefold(s)` use Unicode rules. Normalize with `text.normalize(s[,form])`. |
| Numbers | `text.parse_integer(s[,base])`, `text.parse_real(s)`, `text.format_integer(n[,base])` and `text.format_real(x[,format[,precision]])`. |
| UTF-8 and scalar values | `text.to_bytes(s)`, `text.from_bytes(buffer)`, `text.codepoints(s)` and `text.from_codepoints(sequence)`. |

For a long generated string, store fragments in `sequence("list", "")`, append each with `seq_push`, and join them once. See `text-processing.p` in `examples/core-programming/string-processing`.
)HELP")},
 {"PENTA-core-regex","Regular expressions","Core Programming · Unicode pattern matching",QStringLiteral(R"HELP(
The `regex` namespace matches Unicode text. `regex.is_match` tests for a match anywhere and `regex.matches` tests the whole string. `regex.match` returns the first match with `found`, `start`, `end`, `text` and `captures`. Use `seq_get` on the capture list. Each capture exposes its text, optional name, positions, and whether it participated.

```p
record result = regex.match("rate = 42", "[0-9]+");
assert(result.found && result.start == 8 && result.text == "42");
assert(regex.replace("rate = 42", "[0-9]+", "0") == "rate = 0");
```

Use `regex.find_all(s,pattern[,flags[,limit]])` for nonoverlapping matches, `regex.split(s,pattern[,flags[,max_splits]])` to split, and `regex.replace(s,pattern,replacement[,flags[,limit]])` to substitute. A limit of zero uses all results within the execution bounds. The optional flags string accepts `i` for case-insensitive matching, `m` for multiline anchors, and `s` for dot matching line breaks. Quote literal pattern text with `regex.escape(s)`.

Positions are one-based Unicode scalar indices with an inclusive end. An empty match has `end = start - 1`. A missing capture has `found=false` and zero positions. Replacements can use `$0` for the whole match, `$1` for a numbered capture, `${name}` for a named capture, and `$$` for a literal dollar sign. Double a pattern backslash in source code, as in `"\\p{L}+"`.

See `regex-tokenizer.p` in `examples/core-programming/string-processing` for a tokenizer that reads identifiers, numbers, and operators.
)HELP")},
 {"PENTA-core-serialization","Serialization","Core Programming · JSON and versioned binary",QStringLiteral(R"HELP(
Use `serialize` to save and restore a typed Studio value. JSON is a readable, versioned archive. Binary snapshots store the typed payload in CBOR with a versioned header and checksum.

```p
record sample = options(id=9007199254740993, values=[1.0,2.0]);
string archive = serialize.to_json(sample, true);
record recovered = serialize.from_json(archive, sample);
assert(recovered.id == sample.id);
record bytes = serialize.to_binary(sample);
record restored = serialize.from_binary(bytes, sample);
assert(restored.values(2) == 2.0);
```

A prototype declares the expected type and structure. To restore a class, pass an instance of the same concrete class. Its checked property data includes inherited and private fields. The program supplies the class definition. Restored objects retain their methods and virtual dispatch. For an intentional schema change, store explicitly versioned records and reconstruct the new class in your program.

| Output | Write | Restore |
| --- | --- | --- |
| JSON string | `serialize.to_json(value[,pretty])` | `serialize.from_json(text,prototype)` |
| Binary byte buffer | `serialize.to_binary(value)` | `serialize.from_binary(bytes,prototype)` |
| JSON file | `serialize.save_json(path,value[,overwrite])` | `serialize.load_json(path,prototype)` |
| Binary file | `serialize.save_binary(path,value[,overwrite])` | `serialize.load_binary(path,prototype)` |

Use the file calls for values that exceed the in-memory byte buffer. Paths accept a `path` value or string. Set `overwrite=true` to replace an existing file. See `records-and-arrays.p` and `class-checkpoint.p` in `examples/core-programming/serialization`.
)HELP")},
 {"PENTA-native-functions","Compiled native functions","Core Programming · Native compute kernels",QStringLiteral(R"HELP(
Declare a `native function` in Pentarnion source to compile the whole supported body. The checker verifies the body before it runs. Keep arithmetic, ordered algebra products, local values, and serial loops inside the kernel. Keep plots, file and console I/O, and Parallel Computing Toolbox calls in the calling .p script or worksheet.

Example
```p
native function real repeated_add(real amount) {
    real total = 0.0;
    for (iteration=1:4) {
        total = total + amount;
    }
    return total;
}
assert(repeated_add(2.0) == 8.0);
```

The compiler supports checked `for` and `while` loops, conditionals, `break` and `continue`, and computed indices for supported numeric matrices. Use exact machine integers where selectors or loop bounds require them. Native typed sequences can store real, integer, boolean, complex, or Pentarnion values. Sequence storage, including copies, has a 16 MiB limit per native call. Runtime-shaped matrix input can specialize the compiled body on its shape. The checker reports unsupported statements and operations at their source location. Keep loops bounded, and allow Studio to stop a long-running call.
)HELP")},
 {"PENTA-native-extensions","Studio Native Extensions","Core Programming · External native packages",QStringLiteral(R"HELP(
Use `import extension` to call a C or C++ shared library through a `.pnx.json` package manifest. The manifest defines an explicit namespace of typed functions. Check reads the manifest for parameter, result, and shape information. An explicit call during Run starts the native worker. The worker provides a separate process with a call deadline. Windows packages use DLL files and Linux packages use SO files.

Example from the ordered fields package
```p
use_algebra("A_gamma", gamma=0.6);
import extension "./ordered-fields.pnx.json" as fields;
pentarnion force = fields.rhs(i, 1+i, j, 0.0);
record package = fields.info();
display(package.package_id, package.binary_sha256);
```

The package manifest and platform binary are relative to the example project. A single named result returns directly. Multiple results return a record with named fields. Package authors can pin the shared library with a SHA-256 hash and specify supported gamma bounds. Studio checks the result declaration for the `ode_rhs` and `ode_jacobian` roles. Call both explicitly in Studio source. `fields.info()` reports provenance and returns role labels in `.roles`. Research archives record provenance. Use the original source and matching package to reproduce an extension run. Keep plots and Parallel Computing Toolbox operations in the surrounding script or worksheet.

Open the [ordered fields example](examples/native-extension/ordered-fields.p) and see the package README for build instructions. The example checks a Pentarnion right-hand side, its analytic Jacobian and a column-major batch against Studio calculations. Use `fields.value_and_jacobian(p,A,B,eta)` to return both quantities in one record.
)HELP")},
 {"PENTA-native-extension-sdk","Windows and Linux Extension SDK","sdk/native-extensions/README.md",QStringLiteral(R"HELP(
Write an extension using `penta_native_extension.h` and export `penta_native_extension_query_v1`. Return a descriptor for the requested ABI version. The descriptor names the package, release, and exported functions. The manifest declares each export's parameters and result types. The optional C++20 helper `penta_native_extension.hpp` provides checked spans and converts exceptions into a diagnostic for the caller.

The ABI accepts binary64 real scalars, real matrices, Pentarnions, and Pentarnion matrices. Dense entries use column-major order. A Pentarnion stores five consecutive coordinates in the order 1, i, j, k, ell. The call supplies gamma for A_gamma_v1. Read borrowed input buffers and write only within the supplied output capacity. Publish the actual shape and coefficient count before returning success.

Open the ordered fields project's `project.pprj` to edit the C++ implementation and header. Press F7 from a C++ tab to check the current buffer with GCC. Press F5 from a C++ tab to save edited source and header files and build the `.cpp`, `.cc`, or `.cxx` files listed in the project. The platform output name comes from the root `.pnx.json` manifest. Compiler messages in Problems link to file locations. Select the `.p` tab and press F5 to run the example after building.

You can also build the module with CMake and a C++20 compiler. Open `package/project.pprj` inside the example's build directory to run the result. The full Studio build target is `penta_ordered_fields_extension`. Use the example README and sdk/native-extensions/README.md for the standalone commands and manifest format.
)HELP")},
 {"PENTA-core-collections","Choosing a data structure","Core Programming · Typed collections",QStringLiteral(R"HELP(
Use ordered sequences for indexed data or for a specific processing order. Use keyed collections when an integer or string identifies an entry. Named structs, tagged variants, enums, options and results describe the shape or state of a value. Byte buffers and bitsets hold compact binary data. Tables, trees, tries and geometric indexes support specialized queries.

Constructors take prototypes to define types. A prototype describes the entries a collection accepts. Modification functions return updated values. Assign that result when you want the variable to change. Read operations follow the documented indexing, key and tag rules.

Choose Sequences, Keyed collections, Structured values or Scientific data structures in Core Programming for working syntax. See examples/core-programming/data-structures for paired scripts and worksheets.
)HELP")},
 {"PENTA-core-sequences","Sequences, byte buffers and bitsets","Core Programming · Typed collections",QStringLiteral(R"HELP(
Use `sequence` with a sequence kind and an entry prototype. The list and array expose one-based indexed access. Stack and queue distinguish last-in-first-out and first-in-first-out processing. A deque supports both ends, a priority queue chooses by priority, and a bounded ring keeps the most recent entries when full.

Example
```p
record pending=sequence("queue",0);
pending=seq_push(pending,17);
pending=seq_push(pending,25);
assert(seq_peek(pending)==17);
pending=seq_pop(pending);
assert(seq_size(pending)==1);
```

Use `seq_get`, `seq_set`, `seq_push_front` or `seq_pop_back` where the selected kind supports the operation. Read a value with `seq_peek` before removing it with `seq_pop`. Byte buffers store integers 0 through 255 and can be converted with `bytes_from_hex` and `bytes_hex`. Create a fixed-length `bitset_new`, use `bitset_get` and `bitset_set`, and count set bits with `bitset_count`.

See examples/core-programming/data-structures.
)HELP")},
 {"PENTA-core-oop","Object-Oriented Programming","Core Programming · Language 0.2",QStringLiteral(R"HELP(
Define a `class` to group typed fields and methods in a value object. The `constructor` takes arguments and initializes the class's fields with a list after `:`. Give each field declared in the class one `field(expression)` initializer. A constructor body can validate its arguments. A method reads its current object through `this`.

Example
```p
class Linear {
    private real coefficient;
    constructor(real c) : coefficient(c) {}
    public real evaluate(real x) { return this.coefficient*x; }
    public Linear with_gain(real g) {
        this.coefficient = g;
        return this;
    }
}

Linear first = Linear(2.0);
Linear second = first;
second = second.with_gain(3.0);
assert(first.evaluate(4.0) == 8.0);
assert(second.evaluate(4.0) == 12.0);
```

Assignment copies an object as a value. A property write updates the selected binding and leaves other copies intact. Assign a method's returned value to keep changes made to its local `this`. Use `private` for members owned by the declaring class and `public` for operations callers can use. `static` methods use the class name, as in `Class.method(...)`, and run without a receiver.

To define arithmetic on a value class, declare a public instance method such as `public Displacement operator+(Displacement other)`. In `a + b`, Studio uses `a` as the receiver and `b` as the typed argument. A prefix operator such as `operator-()` has no explicit argument. Comparisons such as `operator==` return `boolean`. Open operator-overloading.p in the Object-oriented programming example to try the syntax.

See examples/core-programming/object-oriented-programming for runnable scripts. The next topics cover inheritance and interface contracts.
)HELP")},
 {"PENTA-core-oop-inheritance","Inheritance and virtual methods","Core Programming · Language 0.2",QStringLiteral(R"HELP(
Use `extends` to give a class one direct base class. `protected` members are visible to the declaring class and derived classes. When the base constructor needs arguments, put `super(...)` first in the derived constructor's initializer list, then initialize the fields declared by the derived class.

An `abstract class` can declare methods with `abstract` and a signature ending in `;`. A concrete derived class implements each abstract method. Mark a base method `virtual` to let a derived class replace its implementation. Mark the replacement `override` and keep its parameter and return types. A virtual call through a base-typed binding uses the object's actual class. Call `super.method(...)` from a derived method to use the base implementation directly. Use `final class` to close a class to further extensions and `public final override` to seal an override in derived classes.

Example
```p
abstract class Model {
    protected real gain;
    constructor(real g) : gain(g) { assert(g > 0.0); }
    public abstract real rhs(real x);
    public virtual real energy() { return this.gain; }
}

class Quadratic extends Model {
    constructor(real g) : super(g) {}
    public override real rhs(real x) { return this.gain*x*x; }
    public override real energy() { return 0.5*super.energy(); }
}

function real evaluate(Model m, real x) { return m.rhs(x); }
Model m = Quadratic(2.0);
assert(evaluate(m, 3.0) == 18.0);
assert(m.energy() == 1.0);
```

See examples/core-programming/object-oriented-programming.
)HELP")},
 {"PENTA-core-oop-interfaces","Interfaces for interchangeable models","Core Programming · Language 0.2",QStringLiteral(R"HELP(
Declare an `interface` with method signatures. Use `implements` followed by a comma-separated list to attach one or more contracts to a class. An implementation provides a public method of the required type for each signature. A matching method inherited from a base class can satisfy the contract. When a variable or parameter has an interface type, call the methods declared in that interface. Studio chooses the implementation from the object passed to it.

Example
```p
interface HasEnergy { real energy(); }
interface HasSlope { real slope(real x); }

class Spring implements HasEnergy, HasSlope {
    private real stiffness;
    constructor(real value) : stiffness(value) {}
    public real energy() { return 0.5*this.stiffness; }
    public real slope(real x) { return this.stiffness*x; }
}

function real measure(HasEnergy source) { return source.energy(); }
Spring spring = Spring(4.0);
assert(measure(spring) == 2.0);
```

See examples/core-programming/object-oriented-programming.
)HELP")},
 {"PENTA-core-keyed","Dictionaries, maps and sets","Core Programming · Typed collections",QStringLiteral(R"HELP(
Use `keyed` to construct a dictionary, sorted map, multimap, set, sorted set or multiset. The key prototype is an integer or a string. For a map, also provide the prototype of an associated value. A multimap keeps multiple values for a key. A multiset keeps multiplicities.

Example
```p
record scores=keyed("dict","",0);
scores=keyed_put(scores,"run-a",17);
if(keyed_contains(scores,"run-a")){display(keyed_get(scores,"run-a"));}
```

Use `keyed_add` to add a set member, `keyed_count` for the multiplicity and `keyed_remove` to remove entries. Use `keyed_keys`, `keyed_range` or `keyed_values` to obtain sequences from a supported collection. Read returned sequences with `seq_get`. Use `set_combine` for set operations.

See examples/core-programming/data-structures.
)HELP")},
 {"PENTA-core-structured-values","Structs, variants, enums, options and results","Core Programming · Typed collections",QStringLiteral(R"HELP(
Use `struct_schema` with an `options` prototype record, then create a checked value with `struct_new`. Read the named fields through `.value` and update compatible fields with `struct_set`. Use `variant_schema` to declare alternatives and `variant_new` to select a case. Read `variant_tag` before extracting a matching alternative with `variant_get`. The extraction case is a literal name.

Use `enum_schema`, `enum_value` and `enum_label` for named, payload-free choices. Use `option_some` and `option_none` to represent a value that may be absent. Check `option_has` before using `option_get`. `result_ok` and `result_error` distinguish an ordinary value from a reported error. Check `result_is_ok` before extracting the appropriate payload.

Example
```p
record absent=option_none(0);
record observed=option_some(17);
assert(!option_has(absent));
if(option_has(observed)){display(option_get(observed));}
```

See examples/core-programming/data-structures.
)HELP")},
 {"PENTA-core-specialized-collections","Scientific data structures","Core Programming · Typed collections",QStringLiteral(R"HELP(
Use `table_column` to create typed columns and `table_create` to combine equal-length named columns. `table_get` returns a cell record with `.type` and `.missing` and a typed value field, such as `.real_value`. Use `table_set` for a cell update and `table_rows` for a row selection.

Use `tree_create` with a parent vector containing one root (parent 0) and optional real node values. `tree_children`, `tree_parent` and `tree_subtree` query one-based node IDs. `tree_add`, `tree_set_parent` and `tree_set_value` return updated trees. Use `trie_create` and `trie_insert` for text keys. `trie_prefix` finds prefix matches and `trie_key` reads a key from the result.

Use `interval_index` for closed intervals and `interval_query` for all intersections with a point or another interval. `spatial_index` indexes a matrix with one point per row. Use `spatial_query` and `spatial_box` for radius or box searches, or `spatial_nearest` for the nearest points. `disjoint_set` and `disjoint_union` build groups, and `disjoint_connected` compares membership.

See examples/core-programming/data-structures.
)HELP")},
