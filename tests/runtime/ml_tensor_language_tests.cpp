#include "runtime/interpreter.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
using penta::runtime::ExecutionOptions;
using penta::runtime::ExecutionResult;
using penta::runtime::InterpreterSession;

std::string lower(std::string_view value) {
    std::string text(value);
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return text;
}

void report(const ExecutionResult& result) {
    for (const auto& d : result.analysis.diagnostics)
        std::cerr << "analysis " << d.code << " at byte " << d.span.offset << ": " << d.message << '\n';
    for (const auto& d : result.runtimeDiagnostics)
        std::cerr << "execution " << d.code << " at byte " << d.span.offset << ": " << d.message << '\n';
    for (const auto& line : result.output) std::cerr << line << '\n';
}

class Checks {
public:
    explicit Checks(const std::filesystem::path& moduleDirectory) {
        options.numericModuleDirectory = std::filesystem::absolute(moduleDirectory);
        options.allowFigures = false;
    }

    ExecutionResult passes(std::string_view purpose, std::string_view source) {
        return requireSuccess(purpose, penta::runtime::execute(source, {}, options));
    }

    ExecutionResult requireSuccess(std::string_view purpose, ExecutionResult result) {
        if (!result.ok()) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
        return result;
    }

    void rejects(std::string_view purpose, std::string_view source,
                 std::initializer_list<std::string_view> expected) {
        requireFailure(purpose, penta::runtime::execute(source, {}, options), expected);
    }

    void requireFailure(std::string_view purpose, const ExecutionResult& result,
                        std::initializer_list<std::string_view> expected) {
        const auto matches = [&](const auto& diagnostics) {
            return std::any_of(diagnostics.begin(), diagnostics.end(), [&](const auto& d) {
                const auto message = lower(d.message);
                return std::any_of(expected.begin(), expected.end(), [&](std::string_view fragment) {
                    return message.find(fragment) != std::string::npos || lower(d.code) == fragment;
                });
            });
        };
        if (result.ok() || (!matches(result.runtimeDiagnostics) && !matches(result.analysis.diagnostics))) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
    }

    ExecutionOptions options;
    unsigned int count = 0;
};

void core(Checks& checks) {
    checks.passes("The absent provider must remain visible through both catalogue entry points.", R"PENTA(
        record all_modules=module_info();
        record advertised=module_info("ml");
        assert(all_modules.ml.name=="ml" && advertised.name=="ml");
        assert(all_modules.ml.status==advertised.status && advertised.status=="missing");
        assert(advertised.available==0 && advertised.loaded==0 && advertised.abi==0);
        matrix ordinary=[2,7,1;4,3,6];
        assert(ordinary(2,1)+ordinary(2,2)+ordinary(2,3)==13);
    )PENTA");
    const auto attempt = penta::runtime::execute(R"PENTA(
        mltensor unavailable=mltensor([2,7,1;4,3,6], options(device="cpu"));
    )PENTA", {}, checks.options);
    if (!attempt.analysis.ok() || std::none_of(attempt.runtimeDiagnostics.begin(), attempt.runtimeDiagnostics.end(),
                                             [](const auto& d) { return d.code == "R2780"; })) {
        report(attempt);
        throw std::runtime_error("A core-only build must recognize the language call and fail at execution.");
    }
    checks.requireFailure("The missing provider should give a toolbox-availability diagnostic.", attempt,
                          {"ml toolbox", "ml provider", "optional ml"});
}

std::string floatingCases(std::string_view device, std::string_view dtype, std::string_view tolerance) {
    std::string source = "use_algebra(\"A_gamma\",gamma=0.375);\n"
           "string requested_device=\"" + std::string(device) + "\";\n"
           "string requested_dtype=\"" + std::string(dtype) + "\";\n"
           "real tolerance=" + std::string(tolerance) + ";\n" + R"PENTA(
        matrix host_a=[2,-1,4;3,5,-2];
        matrix host_b=[7,1;2,3;-1,6];
        mltensor a=mltensor(host_a,options(device=requested_device,dtype="__TEST_DTYPE__"));
        mltensor b=mltensor(host_b,options(device=requested_device,dtype="__TEST_DTYPE__"));
        record a_info=mlinfo(a);
        assert(a_info.device==requested_device && a_info.dtype==requested_dtype);
        assert(a_info.rank==2 && a_info.shape(1)==2 && a_info.shape(2)==3);
        assert(a_info.elements==6);
        matrix returned_a=mlhost(a);
        assert(returned_a(1,2)==-1 && returned_a(2,1)==3 && returned_a(2,3)==-2);

        mltensor product=mlmatmul(a,b);
        assert(mlinfo(product).device==requested_device);
        mlsync(product);
        matrix product_host=mlhost(product);
        assert(abs(product_host(1,1)-8)<tolerance && abs(product_host(1,2)-23)<tolerance);
        assert(abs(product_host(2,1)-33)<tolerance && abs(product_host(2,2)-6)<tolerance);
        mltensor cpu_a=mltensor(host_a,options(device="cpu",dtype="__TEST_DTYPE__"));
        mltensor cpu_b=mltensor(host_b,options(device="cpu",dtype="__TEST_DTYPE__"));
        matrix cpu_product=mlhost(mlmatmul(cpu_a,cpu_b));
        assert(norm(product_host-cpu_product,"fro")<tolerance);

        mltensor bias=mltensor(tensor([10,20,30],[3]),options(device=requested_device,dtype="__TEST_DTYPE__"));
        mltensor scalar_tensor=mltensor(2.0,options(device=requested_device,dtype="__TEST_DTYPE__"));
        tensor shifted=mlhost(mlscale(mlmul(mladd(a,bias),scalar_tensor),0.5));
        assert(shifted(1,1)==12 && shifted(1,2)==19 && shifted(2,3)==28);
        mltensor total=mlsum(a);
        assert(mlinfo(total).rank==0 && mlinfo(total).elements==1);
        assert(mlinfo(total).device==requested_device && mlhost(total)==11);
        real average=mlhost(mlmean(a));
        assert(abs(average-11.0/6.0)<tolerance);

        tensor<2,3,2> cube=tensor(0.0,[2,3,2]);
        for (first_axis=1:2) {
            for (second_axis=1:3) {
                for (third_axis=1:2) {
                    cube(first_axis,second_axis,third_axis)=100*first_axis+10*second_axis+third_axis;
                }
            }
        }
        mltensor field=mltensor(cube,options(device=requested_device,dtype="__TEST_DTYPE__"));
        assert(mlinfo(field).shape==[2,3,2] && mlinfo(field).rank==3);
        tensor restored=mlhost(field);
        for (first_axis=1:2) {
            for (second_axis=1:3) {
                for (third_axis=1:2) {
                    assert(restored(first_axis,second_axis,third_axis)==100*first_axis+10*second_axis+third_axis);
                }
            }
        }
        tensor folded=mlhost(mlsum(field,1));
        assert(tensorinfo(folded).shape==[3,2]);
        assert(folded(1,1)==322 && folded(1,2)==324 && folded(3,2)==364);
        tensor kept=mlhost(mlsum(field,2,1));
        assert(tensorinfo(kept).shape==[2,1,2] && kept(2,1,2)==666);
        tensor flat_field=mlhost(mlreshape(field,[12]));
        assert(flat_field(1)==111 && flat_field(2)==112 && flat_field(3)==121);
        assert(flat_field(7)==211 && flat_field(12)==232);

        algebra Q=builtin_algebra("quaternion");
        tensor<Q,2,3> orientations=tensor(Q.i,[2,3]);
        for (first_axis=1:2) {
            for (second_axis=1:3) {
                real base=100*first_axis+10*second_axis;
                orientations(first_axis,second_axis)=element(Q,[base+1,base+2,base+3,base+4]);
            }
        }
        mltensor algebra_batch=mltensor(orientations,options(device=requested_device,dtype="__TEST_DTYPE__"));
        record algebra_metadata=mlinfo(algebra_batch);
        record original_algebra=algebra_info(Q);
        assert(algebra_metadata.rank==2 && algebra_metadata.shape==[2,3]);
        assert(algebra_metadata.algebra_id==original_algebra.id);
        assert(algebra_metadata.algebra_hash==original_algebra.hash);
        assert(algebra_metadata.basis==original_algebra.basis_labels);
        tensor restored_algebra=mlhost(mlscale(algebra_batch,2));
        assert(tensorinfo(restored_algebra).algebra_hash==original_algebra.hash);
        for (first_axis=1:2) {
            for (second_axis=1:3) {
                for (coordinate=0:3) {
                    real value=2*(100*first_axis+10*second_axis+coordinate+1);
                    assert(coeff(restored_algebra(first_axis,second_axis),coordinate)==value);
                }
            }
        }
        tensor algebra_sum_host=mlhost(mlsum(algebra_batch,1));
        assert(tensorinfo(algebra_sum_host).algebra_hash==original_algebra.hash);
        assert(coeff(algebra_sum_host(3),0)==362 && coeff(algebra_sum_host(3),3)==368);

        tensor<pentarnion,2> family=tensor(pent([2,3,4,5,6]),[2]);
        family(2)=pent([7,8,9,10,11]);
        mltensor family_ml=mltensor(family,options(device=requested_device,dtype="__TEST_DTYPE__"));
        record family_info=mlinfo(family_ml);
        assert(family_info.has_gamma==1 && family_info.gamma==0.375);
        tensor family_host=mlhost(mlto(family_ml,"cpu"));
        assert(tensorinfo(family_host).gamma==0.375 && coeff(family_host(2),4)==11);
    )PENTA";
    constexpr std::string_view dtypeMarker = "__TEST_DTYPE__";
    for (auto at = source.find(dtypeMarker); at != std::string::npos;
         at = source.find(dtypeMarker, at + dtype.size()))
        source.replace(at, dtypeMarker.size(), dtype);
    return source;
}

void exactCases(Checks& checks) {
    checks.passes("Int64 transport preserves the full range and values past binary64 precision.", R"PENTA(
        tensor<bigint,4> wide=tensor((bigint("-9223372036854775808"),bigint("9223372036854775807"),
                                      bigint("9007199254740993"),bigint("-9007199254740993")),[4],"bigint");
        mltensor integers=mltensor(wide,options(device="cpu"));
        assert(mlinfo(integers).dtype=="int64" && mlinfo(integers).rank==1);
        tensor result=mlhost(integers);
        assert(tensorinfo(result).entry_type=="bigint");
        assert(result(1)==bigint("-9223372036854775808") && result(2)==bigint("9223372036854775807"));
        assert(result(3)==bigint("9007199254740993") && result(4)==bigint("-9007199254740993"));
        mltensor exact_scalar=mltensor(9007199254740993,options(dtype="int64",device="cpu"));
        integer scalar_result=mlhost(exact_scalar);
        assert(scalar_result==9007199254740993 && mlinfo(exact_scalar).rank==0);
        logicalmatrix source_mask=logical([1,0,1;0,1,0]);
        mltensor mask=mltensor(source_mask,options(dtype="bool",device="cpu"));
        logicalmatrix returned_mask=mlhost(mask);
        assert(mlinfo(mask).dtype=="bool");
        assert(returned_mask(1,1) && !returned_mask(1,2) && returned_mask(2,2));
    )PENTA");
    checks.rejects("Out-of-range exact integers must fail before narrowing.", R"PENTA(
        tensor<bigint,1> wide=tensor(bigint("9223372036854775808"),[1]);
        mltensor invalid_int=mltensor(wide,options(dtype="int64",device="cpu"));
    )PENTA", {"int64", "integer range"});
    checks.rejects("A fractional real must fail an int64 import.", R"PENTA(
        mltensor invalid_int=mltensor([0,1.5],options(dtype="int64",device="cpu"));
    )PENTA", {"int64", "integral"});
    checks.rejects("A non-binary numerical value must fail a bool import.", R"PENTA(
        mltensor invalid_flag=mltensor([0,2],options(dtype="bool",device="cpu"));
    )PENTA", {"bool", "0 or 1"});
    checks.rejects("Exact values that cannot be represented must not take an implicit floating path.", R"PENTA(
        tensor<rational,1> exact_value=tensor(rational(1,7),[1]);
        mltensor missing_conversion=mltensor(exact_value,options(device="cpu"));
    )PENTA", {"exact", "rational", "precision", "conversion"});
}

void cleanup(Checks& checks) {
    auto bounded = checks.options;
    bounded.maxMlTensorBytes = 32;
    bounded.maxMlRetainedBytes = 32;
    InterpreterSession session;
    checks.requireSuccess("An alias should retain the same lease without a second allocation.",
        session.submit(R"PENTA(
            mltensor owner=mltensor([4,7,8],options(device="cpu",dtype="float64"));
            mltensor alias=owner;
            clear owner;
            matrix preserved=mlhost(alias);
            assert(preserved(1,3)==8);
        )PENTA", {}, bounded));
    checks.requireFailure("Another live allocation should exceed the aggregate retained-byte limit.",
        session.submit(R"PENTA(
            mltensor second=mltensor([1,2],options(device="cpu",dtype="float64"));
        )PENTA", {}, bounded), {"r2783", "byte", "allocation", "budget", "limit"});
    checks.requireSuccess("The persistent session can clear the final resident alias.",
        session.submit("clear alias;", {}, bounded));
    checks.requireSuccess("Releasing the last alias must return its byte allowance.",
        session.submit(R"PENTA(
            mltensor replacement=mltensor([1,2],options(device="cpu",dtype="float64"));
            assert(mlinfo(replacement).bytes==16);
        )PENTA", {}, bounded));
    bounded.maxMlTensorBytes = 8;
    checks.requireFailure("An individual tensor should also respect its own byte limit.",
        session.submit(R"PENTA(
            mltensor oversized=mltensor([1,2],options(device="cpu",dtype="float64"));
        )PENTA", {}, bounded), {"r2783", "byte", "allocation", "budget", "limit"});
}

bool cpu(Checks& checks) {
    checks.passes("Reading either inventory must not load the installed provider.", R"PENTA(
        record all_modules=module_info();
        record advertised=module_info("ml");
        assert(all_modules.ml.name=="ml" && advertised.name=="ml");
        assert(advertised.available==1 && advertised.loaded==0);
        assert(all_modules.ml.available==advertised.available && all_modules.ml.loaded==0);
    )PENTA");
    checks.passes("CPU float64 conversion, independent coordinates, and algebra metadata.",
                  floatingCases("cpu", "float64", "1e-12"));
    checks.passes("CPU float32 conversion, independent coordinates, and algebra metadata.",
                  floatingCases("cpu", "float32", "1e-5"));
    exactCases(checks);
    cleanup(checks);
    checks.rejects("Incompatible bias shape must be reported explicitly.", R"PENTA(
        mltensor a=mltensor([2,3,4;5,6,7],options(device="cpu"));
        mltensor b=mltensor(tensor([9,8],[2]),options(device="cpu"));
        mltensor invalid_bias=mladd(a,b);
    )PENTA", {"r2782", "shape", "broadcast"});
    checks.rejects("One-based axes must reject zero.", R"PENTA(
        mltensor a=mltensor([2,3;5,6],options(device="cpu"));
        mltensor invalid_axis=mlsum(a,0);
    )PENTA", {"axis", "one-based"});
    checks.rejects("Matrix products must reject an invalid inner dimension.", R"PENTA(
        mltensor a=mltensor([2,3,4;5,6,7],options(device="cpu"));
        mltensor invalid_product=mlmatmul(a,a);
    )PENTA", {"r2782", "matrix multiplication"});
    checks.rejects("Explicitly selecting an invalid CUDA index must never fall back.", R"PENTA(
        mltensor a=mltensor(2.0,options(device="cpu"));
        mltensor unavailable=mlto(a,"cuda:9999");
    )PENTA", {"r2781", "cuda", "device"});
    checks.rejects("A binary operation must reject mixed floating dtypes.", R"PENTA(
        mltensor a=mltensor([1,2],options(device="cpu",dtype="float32"));
        mltensor b=mltensor([1,2],options(device="cpu",dtype="float64"));
        mltensor invalid_dtype=mlmul(a,b);
    )PENTA", {"r2782", "dtype"});
    checks.rejects("Equal-width tensors with distinct algebra definitions cannot be mixed.", R"PENTA(
        algebra H=builtin_algebra("quaternion");
        algebra S=builtin_algebra("split_quaternion");
        mltensor a=mltensor(tensor(H.i,[2,3]),options(device="cpu"));
        mltensor b=mltensor(tensor(S.i,[2,3]),options(device="cpu"));
        mltensor invalid_algebra=mladd(a,b);
    )PENTA", {"r2782", "algebra"});
    const auto devices = checks.passes("Device reporting and auto resolution must agree.", R"PENTA(
        record hardware=mldevices();
        assert(hardware.cpu==1);
        assert(hardware.cuda_count>=0);
        assert(hardware.auto_device=="cpu" || hardware.auto_device=="cuda:0");
        record installed=module_info("ml");
        assert(installed.available==1 && installed.loaded==1 && installed.abi==65536);
        mltensor automatic=mltensor(2.0,options(device="auto"));
        assert(mlinfo(automatic).device==hardware.auto_device);
        display(hardware.cuda_count);
    )PENTA");
    if (devices.output.size() != 1) throw std::runtime_error("Expected a single CUDA device count.");
    const bool cuda = devices.output.front() != "0";
    if (!cuda)
        checks.rejects("Explicit CUDA on a CPU-only runner must not silently fall back.", R"PENTA(
            mltensor unavailable=mltensor([2,7,1;4,3,6],options(device="cuda:0"));
        )PENTA", {"r2781", "cuda", "device"});
    return cuda;
}

void cuda(Checks& checks) {
    checks.passes("An explicit CUDA float64 kernel must match CPU with device residency intact.",
                  floatingCases("cuda:0", "float64", "1e-12"));
    checks.passes("An explicit CUDA float32 kernel must match CPU with device residency intact.",
                  floatingCases("cuda:0", "float32", "1e-5"));
    checks.rejects("A direct binary operation must reject different resident devices.", R"PENTA(
        mltensor local_tensor=mltensor([1,2;3,4],options(device="cpu"));
        mltensor device_tensor=mlto(local_tensor,"cuda:0");
        mltensor accidentally_mixed=mladd(local_tensor,device_tensor);
    )PENTA", {"device"});
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: penta_ml_tensor_language_tests core|cpu|cuda|cuda-optional <modules-directory>\n";
        return 2;
    }
    try {
        const std::string mode = argv[1];
        Checks checks(argv[2]);
        if (mode == "core") core(checks);
        else if (mode == "cpu" || mode == "cuda" || mode == "cuda-optional") {
            const bool available = cpu(checks);
            if (mode != "cpu") {
                if (!available) {
                    if (mode == "cuda") throw std::runtime_error("Strict CUDA acceptance requires a usable CUDA device");
                    std::cout << "SKIP: no usable CUDA device (" << checks.count << " CPU checks passed)\n";
                    return 77;
                }
                cuda(checks);
            } else if (!available) std::cout << "CUDA hardware comparison skipped on this runner.\n";
        } else throw std::runtime_error("Unknown ML regression mode: " + mode);
        std::cout << "PASS " << checks.count << " ML tensor language checks (" << mode << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
