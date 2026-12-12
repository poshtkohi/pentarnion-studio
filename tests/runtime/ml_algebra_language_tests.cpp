#include "runtime/interpreter.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
namespace fs = std::filesystem;
using penta::runtime::ExecutionOptions;
using penta::runtime::ExecutionResult;

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

void report(const ExecutionResult& result) {
    for (const auto& d : result.analysis.diagnostics)
        std::cerr << "analysis " << d.code << " at byte " << d.span.offset << ": " << d.message << '\n';
    for (const auto& d : result.runtimeDiagnostics)
        std::cerr << "execution " << d.code << " at byte " << d.span.offset << ": " << d.message << '\n';
    for (const auto& line : result.output) std::cerr << line << '\n';
}

class Scratch {
public:
    Scratch() {
        const auto root = fs::temp_directory_path();
        const auto nonce = std::chrono::steady_clock::now().time_since_epoch().count();
        for (int attempt = 0; attempt < 100; ++attempt) {
            const auto candidate = root / ("penta-ml-algebra-" + std::to_string(nonce) + "-" +
                                          std::to_string(attempt));
            if (fs::create_directory(candidate)) {
                path = candidate;
                return;
            }
        }
        throw std::runtime_error("Unable to create isolated ML algebra test directory");
    }
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    fs::path path;
};

void replace(std::string& source, std::string_view oldText, std::string_view newText) {
    for (auto at = source.find(oldText); at != std::string::npos; at = source.find(oldText, at + newText.size()))
        source.replace(at, oldText.size(), newText);
}

std::string read(const fs::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) throw std::runtime_error("Cannot read ML algebra fixture " + path.string());
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}

class Checks {
public:
    explicit Checks(const fs::path& modules) {
        options.numericModuleDirectory = fs::absolute(modules);
        options.dataDirectory = scratch.path;
        options.allowFigures = false;
        std::ofstream table(scratch.path / "rational-product.json");
        // Real-coordinate algebra with unit and u*v=v/3, while v*u=0.
        table << R"JSON({
            "format":"StudioAlgebraDefinition", "version":1, "name":"Ordered rational product",
            "dimension":3, "basis":["one","u","v"], "coefficient_domain":"rational",
            "unit":["1","0","0"], "omitted_products":"zero", "products":[
                {"left":0,"right":0,"terms":[[0,"1"]]},
                {"left":0,"right":1,"terms":[[1,"1"]]},
                {"left":1,"right":0,"terms":[[1,"1"]]},
                {"left":0,"right":2,"terms":[[2,"1"]]},
                {"left":2,"right":0,"terms":[[2,"1"]]},
                {"left":1,"right":2,"terms":[[2,"1/3"]]}
            ]
        })JSON";
        require(table.good(), "Write imported rational algebra fixture");
    }

    ExecutionResult run(std::string_view purpose, std::string_view source) {
        auto result = penta::runtime::execute(source, {}, options);
        if (!result.ok()) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
        return result;
    }

    void failure(std::string_view purpose, const ExecutionResult& result,
                 std::initializer_list<std::string_view> fragments) {
        auto messagesContain = [&](const auto& messages) {
            return std::any_of(messages.begin(), messages.end(), [&](const auto& d) {
                return std::any_of(fragments.begin(), fragments.end(), [&](auto fragment) {
                    return d.code == fragment || d.message.find(fragment) != std::string::npos;
                });
            });
        };
        if (result.ok() || (!messagesContain(result.analysis.diagnostics) && !messagesContain(result.runtimeDiagnostics))) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
    }

    void rejects(std::string_view purpose, std::string_view source,
                 std::initializer_list<std::string_view> fragments) {
        failure(purpose, penta::runtime::execute(source, {}, options), fragments);
    }

    Scratch scratch;
    ExecutionOptions options;
    int count = 0;
};

std::string placement(std::string_view device, std::string_view dtype) {
    return "string device_name=\"" + std::string(device) + "\";\nstring dtype_name=\"" +
           std::string(dtype) + "\";\n";
}

struct AlgebraCase {
    const char* label;
    const char* definitions;
    const char* entryType;
    const char* coefficients;
    const char* x;
    const char* y;
    const char* u;
    const char* v;
    int width;
};

constexpr std::array algebraCases{
    AlgebraCase{"Hamilton quaternions", "algebra A=builtin_algebra(\"quaternion\");",
                "A", "algebra_coefficients", "element(A,[1,-2,3,0.5])", "element(A,[2,1,-3,1.5])",
                "A.i", "A.j", 4},
    AlgebraCase{"octonions", "algebra A=builtin_algebra(\"octonion\");",
                "A", "algebra_coefficients", "element(A,[1,-2,3,0.5,2.5,1,-1,2])",
                "element(A,[2,1,-3,1.5,-1,3,1,2])", "A.e1", "A.e2", 8},
    AlgebraCase{"imported rational algebra", "algebra A=import_algebra(\"rational-product.json\");",
                "A", "algebra_coefficients", "element(A,[1,-2,3])", "element(A,[2,1,-3])",
                "A.u", "A.v", 3},
    AlgebraCase{"Pentarnions at gamma=1", "use_algebra(\"A_gamma\",gamma=1);",
                "pentarnion", "penta_row", "pent([1,-2,3,0.5,2.5])", "pent([2,1,-3,1.5,-1])", "i", "j", 5},
    AlgebraCase{"five-dimensional Pentarnions at gamma=0", "use_algebra(\"A_gamma\",gamma=0);",
                "pentarnion", "penta_row", "pent([1,-2,3,0.5,2.5])", "pent([2,1,-3,1.5,-1])", "i", "j", 5},
};

const char* pentaRow = R"PENTA(
    function matrix penta_row(pentarnion p) {
        return [coeff(p,0),coeff(p,1),coeff(p,2),coeff(p,3),coeff(p,4)];
    }
)PENTA";

std::string algebraScript(std::string source, const AlgebraCase& fixture,
                          std::string_view device, std::string_view dtype) {
    replace(source, "$WIDTH", std::to_string(fixture.width));
    replace(source, "$ENTRY", fixture.entryType);
    replace(source, "$DTYPE", dtype);
    replace(source, "$ROW", fixture.coefficients);
    replace(source, "$XX", fixture.x);
    replace(source, "$YY", fixture.y);
    replace(source, "$U", fixture.u);
    replace(source, "$V", fixture.v);
    const bool isFamily = std::string_view(fixture.entryType) == "pentarnion";
    replace(source, "$MAKE", isFamily ? "(row(1)+row(2)*i+row(3)*j+row(4)*k+row(5)*ell)" : "element(A,row)");
    replace(source, "$R_OP", isFamily ? "rightop" : "algebra_rightop");
    replace(source, "$L_OP", isFamily ? "leftop" : "algebra_leftop");
    return std::string(fixture.definitions) + '\n' + (isFamily ? pentaRow : "") +
           placement(device, dtype) + source;
}

void forward(Checks& checks, std::string_view device, std::string_view dtype) {
    for (const auto& fixture : algebraCases) {
        checks.run(fixture.label, algebraScript(R"PENTA(
            real tol=4e-12;
            if (dtype_name=="float32") { tol=2e-5; }
            integer dimension=$WIDTH;
            matrix basis=eye(dimension);
            tensor<$ENTRY,$WIDTH> native_basis=tensor($U,[$WIDTH]);
            for (n=1:dimension) {
                matrix row=basis(n,:);
                native_basis(n)=$MAKE;
            }
            for (li=1:dimension) {
                for (ri=1:dimension) {
                    mltensor ordered=mlalgmul(mltensor(native_basis(li),options(device=device_name,dtype="$DTYPE")),mltensor(native_basis(ri),options(device=device_name,dtype="$DTYPE")));
                    assert(mlinfo(ordered).device==device_name && mlinfo(ordered).dtype==dtype_name);
                    matrix found=mlhost(mlreshape(mlcoords(ordered),[1,dimension]),"matrix");
                    assert(norm(found-$ROW(native_basis(li)*native_basis(ri)),"fro")<tol);
                }
            }

            tensor<$ENTRY,2> x=tensor($XX,[2]);
            tensor<$ENTRY,2> y=tensor($YY,[2]);
            x(2)=$V+2*$U;
            y(2)=$U-3*$V;
            mltensor x_resident=mltensor(x,options(device=device_name,dtype="$DTYPE"));
            mltensor y_resident=mltensor(y,options(device=device_name,dtype="$DTYPE"));
            mltensor prod=mlalgmul(x_resident,y_resident);
            mltensor reversed=mlalgmul(y_resident,x_resident);
            mltensor one_slot=mltensor(x(1),options(device=device_name,dtype="$DTYPE"));
            mltensor shared=mlalgmul(one_slot,y_resident);
            mltensor cpu_prod=mlalgmul(mltensor(x,options(device="cpu",dtype="$DTYPE")),mltensor(y,options(device="cpu",dtype="$DTYPE")));
            record meta=mlinfo(prod);
            assert(meta.device==device_name && meta.dtype==dtype_name && meta.shape==[2]);
            assert(meta.coefficient_evidence=="floating_approximation");
            assert(meta.algebra_hash==mlinfo(x_resident).algebra_hash);
            assert(mlinfo(mlcoords(prod)).shape==[2,dimension]);
            assert(mlinfo(mlcoords(prod)).coefficient_evidence=="floating_coordinates");

            matrix table_prod=mlhost(mlcoords(prod),"matrix");
            matrix table_reverse=mlhost(mlcoords(reversed),"matrix");
            matrix table_shared=mlhost(mlcoords(shared),"matrix");
            assert(norm(table_prod-table_reverse,"fro")>0.01);
            assert(norm(table_prod-mlhost(mlcoords(cpu_prod),"matrix"),"fro")<tol);
            for (n=1:2) {
                assert(norm(table_prod(n,:)-$ROW(x(n)*y(n)),"fro")<tol);
                assert(norm(table_reverse(n,:)-$ROW(y(n)*x(n)),"fro")<tol);
                assert(norm(table_shared(n,:)-$ROW(x(1)*y(n)),"fro")<tol);
            }
            mltensor rebuilt=mlwrap(mlcoords(prod),one_slot);
            assert(mlinfo(rebuilt).algebra_hash==meta.algebra_hash);
            assert(mlinfo(rebuilt).shape==meta.shape);
            assert(mlhost(coordinate_mse(rebuilt,prod),"scalar")==0);
            mltensor blended=mladd(rebuilt,mlsub(prod,prod));
            assert(mlhost(coordinate_mse(blended,prod),"scalar")==0);

            matrix perturbation=ones(2,dimension);
            perturbation(1,1)=3;
            mltensor perturbed=mlwrap(mladd(mlcoords(prod),mltensor(perturbation,options(device=device_name,dtype="$DTYPE"))),one_slot);
            real mse=mlhost(coordinate_mse(prod,perturbed),"scalar");
            assert(abs(mse-(1+4/dimension))<tol);
        )PENTA", fixture, device, dtype));
    }
}

void backward(Checks& checks, std::string_view device, std::string_view dtype) {
    for (const auto& fixture : algebraCases) {
        checks.run(fixture.label, algebraScript(R"PENTA(
            function mltensor probe(mltensor x,mltensor y,mltensor weights) {
                return mlsum(mlmul(mlcoords(mlalgmul(x,y)),weights));
            }
            function mltensor roundtrip_probe(mltensor coords,mltensor witness,mltensor weights) {
                return mlsum(mlmul(mlcoords(mlwrap(coords,witness)),weights));
            }

            real tol=6e-12;
            if (dtype_name=="float32") { tol=6e-5; }
            integer dimension=$WIDTH;
            tensor<$ENTRY,2> x=tensor($XX,[2]);
            tensor<$ENTRY,2> y=tensor($YY,[2]);
            x(2)=$V+2*$U;
            y(2)=$U-3*$V;
            matrix g=ones(2,dimension);
            for (n=1:dimension) {
                g(1,n)=0.5*n-3;
                g(2,n)=3-0.25*n;
            }
            mltensor x_resident=mltensor(x,options(device=device_name,dtype="$DTYPE"));
            mltensor y_resident=mltensor(y,options(device=device_name,dtype="$DTYPE"));
            mltensor weights=mltensor(g,options(device=device_name,dtype="$DTYPE"));
            record derivatives=mlvaluegrad(@probe,options(x=x_resident,y=y_resident),options(weights=weights));
            assert(derivatives.used.x==1 && derivatives.used.y==1);
            mltensor dx=derivatives.gradients.x;
            mltensor dy=derivatives.gradients.y;
            assert(mlinfo(dx).device==device_name && mlinfo(dy).device==device_name);
            matrix dx_rows=mlhost(mlcoords(dx),"matrix");
            matrix dy_rows=mlhost(mlcoords(dy),"matrix");
            for (n=1:2) {
                matrix upstream=transpose(g(n,:));
                matrix ref_x=transpose($R_OP(y(n)))*upstream;
                matrix ref_y=transpose($L_OP(x(n)))*upstream;
                assert(norm(transpose(dx_rows(n,:))-ref_x,"fro")<tol);
                assert(norm(transpose(dy_rows(n,:))-ref_y,"fro")<tol);
            }

            record cpu_grad=mlvaluegrad(@probe,options(x=mltensor(x,options(device="cpu",dtype="$DTYPE")),y=mltensor(y,options(device="cpu",dtype="$DTYPE"))),
                options(weights=mltensor(g,options(device="cpu",dtype="$DTYPE"))));
            assert(norm(dx_rows-mlhost(mlcoords(cpu_grad.gradients.x),"matrix"),"fro")<tol);
            assert(norm(dy_rows-mlhost(mlcoords(cpu_grad.gradients.y),"matrix"),"fro")<tol);

            mltensor shared_x=mltensor(x(1),options(device=device_name,dtype="$DTYPE"));
            record broadcast=mlvaluegrad(@probe,options(x=shared_x),options(y=y_resident,weights=weights));
            matrix expected_shared=transpose($R_OP(y(1)))*transpose(g(1,:))
                +transpose($R_OP(y(2)))*transpose(g(2,:));
            matrix got_shared=mlhost(mlreshape(mlcoords(broadcast.gradients.x),[dimension,1]),"matrix");
            assert(broadcast.used.x==1 && norm(got_shared-expected_shared,"fro")<tol);

            % Check centered differences on the independent native algebra implementation.
            if (dtype_name=="float64") {
                real h=1e-5;
                matrix basis=eye(dimension);
                for (n=1:dimension) {
                    matrix row=basis(n,:);
                    tensor<$ENTRY,1> direction=tensor($MAKE,[1]);
                    real plus=0;
                    real minus=0;
                    for (sample=1:2) {
                        matrix forward_value=$ROW((x(1)+h*direction(1))*y(sample))*transpose(g(sample,:));
                        plus=plus+forward_value(1,1);
                        matrix backward_value=$ROW((x(1)-h*direction(1))*y(sample))*transpose(g(sample,:));
                        minus=minus+backward_value(1,1);
                    }
                    assert(abs((plus-minus)/(2*h)-got_shared(n,1))<8e-8);
                }
            }

            mltensor resident_coords=mlcoords(x_resident);
            record wrapped_grad=mlvaluegrad(@roundtrip_probe,options(coords=resident_coords),
                options(witness=shared_x,weights=weights));
            matrix wrapped_matrix=mlhost(wrapped_grad.gradients.coords,"matrix");
            assert(norm(wrapped_matrix-g,"fro")<tol);
        )PENTA", fixture, device, dtype));
    }
}

void rejectsInvalidArguments(Checks& checks) {
    const std::string q =
        "algebra A=builtin_algebra(\"quaternion\");\n" + placement("cpu", "float64") +
        "mltensor witness=mltensor(A.i,options(device=device_name,dtype=\"float64\"));\n";
    const std::string alternate = R"PENTA(algebra B=import_algebra("rational-product.json");
        mltensor other=mltensor(B.v,options(device=device_name,dtype="float64"));
    )PENTA";
    checks.rejects("mlalgmul rejects different algebra definitions", q + alternate + "mlalgmul(witness,other);",
                   {"algebra", "incompatible"});
    checks.rejects("mlwrap rejects coordinates with the wrong width",
                   q + "mlwrap(mltensor([1,2,3],options(device=device_name,dtype=\"float64\")),witness);",
                   {"coordinate", "shape", "width"});
    checks.rejects("mlalgmul rejects incompatible sample extents", q + R"PENTA(
        mltensor lhs=mltensor(tensor(A.i,[2]),options(device=device_name,dtype="float64"));
        mltensor rhs=mltensor(tensor(A.j,[3]),options(device=device_name,dtype="float64"));
        mlalgmul(lhs,rhs);
    )PENTA", {"batch", "broadcast", "shape", "extent"});
    checks.rejects("coordinate_mse rejects incompatible layouts", q + R"PENTA(
        mltensor lhs=mltensor(tensor(A.i,[2]),options(device=device_name,dtype="float64"));
        coordinate_mse(lhs,witness);
    )PENTA", {"shape", "layout", "match"});
    checks.rejects("mlalgmul rejects different dtype", q + R"PENTA(
        mltensor single=mltensor(A.i,options(dtype="float32",device="cpu"));
        mlalgmul(witness,single);
    )PENTA", {"dtype", "same", "match"});
    checks.rejects("mlscale rejects a non-scalar trainable coefficient", q + R"PENTA(
        mlscale(mltensor([1,2],options(device=device_name,dtype="float64")),witness);
    )PENTA", {"scalar", "rank", "shape"});

    checks.run("Save a gamma=1 identity model", R"PENTA(
        use_algebra("A_gamma",gamma=1);
        function mltensor identity(mltensor a) { return a; }
        mltensor old_family=mltensor(i,options(dtype="float64",device="cpu"));
        mlmodel identity_model=mlbuild(@identity,options(a=mlconstant(old_family)));
        mlsave(identity_model,"gamma-one.model.json",options(overwrite=1));
    )PENTA");
    const auto loaded = R"PENTA(
        use_algebra("A_gamma",gamma=0);
        function mltensor identity(mltensor a) { return a; }
        mlmodel loaded_model=mlload(@identity,"gamma-one.model.json",options(device="cpu"));
        mltensor old_family=mlpredict(loaded_model,options());
        mltensor new_family=mltensor(i,options(dtype="float64",device="cpu"));
        assert(mlinfo(old_family).gamma==1 && mlinfo(new_family).gamma==0);
    )PENTA";
    checks.run("Restore resident metadata across different active gamma", loaded);
    checks.rejects("mlalgmul rejects different gamma at equal coordinate count",
                   std::string(loaded) + "mlalgmul(old_family,new_family);",
                   {"gamma", "algebra", "incompatible"});
}

void demos(Checks& checks, const fs::path& directory,
           std::string_view device, std::string_view dtype) {
    for (const auto* example : {"bracket-field-fit.p", "right-alternative-controls.p"}) {
        auto source = read(directory / example);
        replace(source, "string study_device=\"cpu\"", "string study_device=\"" + std::string(device) + "\"");
        replace(source, "string study_dtype=\"float64\"", "string study_dtype=\"" + std::string(dtype) + "\"");
        replace(source, "dtype=\"float64\"", "dtype=\"" + std::string(dtype) + "\"");
        const auto result = checks.run(example, source);
        std::cout << example << " (" << device << ", " << dtype << ")";
        for (const auto& line : result.output) std::cout << ' ' << line;
        std::cout << '\n';
    }
}

void core(Checks& checks) {
    const auto result = penta::runtime::execute(R"PENTA(
        function mltensor field(mltensor x,mltensor theta) {
            mltensor square=mlalgmul(x,x);
            mltensor rebound=mlwrap(mlcoords(square),x);
            return rebound+mlscale(theta,square-rebound);
        }
        function mltensor loss(mltensor pred,mltensor target) {
            return coordinate_mse(pred,target);
        }
        mltensor x=mltensor(i,options(device="cpu",dtype="float64"));
    )PENTA", {}, checks.options);
    require(result.analysis.ok(), "Static ML algebra syntax must remain available in the OFF profile.");
    checks.failure("Core-only ML syntax must be checked before the missing provider is reported", result,
                   {"R2780", "optional ML", "provider"});
}

bool usableCuda(Checks& checks) {
    const auto result = checks.run("Detect available CUDA devices", "display(mldevices().cuda_count);");
    require(result.output.size() == 1, "CUDA check returned an unexpected result");
    return result.output.front() != "0";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "Usage: penta_ml_algebra_language_tests core|cpu|cuda|cuda-optional "
                     "<modules-directory> <examples-directory>\n";
        return 2;
    }
    try {
        const std::string_view mode = argv[1];
        Checks checks(argv[2]);
        if (mode == "core") {
            core(checks);
        } else if (mode == "cpu" || mode == "cuda" || mode == "cuda-optional") {
            if (mode != "cpu" && !usableCuda(checks)) {
                if (mode == "cuda") throw std::runtime_error("Strict ML algebra acceptance requires usable CUDA");
                std::cout << "SKIP: no usable CUDA device\n";
                return 77;
            }
            const char* device = mode == "cpu" ? "cpu" : "cuda:0";
            for (const auto* dtype : {"float64", "float32"}) {
                forward(checks, device, dtype);
                backward(checks, device, dtype);
                demos(checks, argv[3], device, dtype);
            }
            if (mode == "cpu") rejectsInvalidArguments(checks);
        } else {
            throw std::runtime_error("Unknown ML algebra regression mode");
        }
        std::cout << "PASS " << checks.count << " ML algebra language checks (" << mode << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
