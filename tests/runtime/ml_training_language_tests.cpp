#include "runtime/interpreter.hpp"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>

namespace {
using namespace std::chrono_literals;
using penta::runtime::BackgroundJobs;
using penta::runtime::ExecutionOptions;
using penta::runtime::ExecutionResult;
using penta::runtime::InterpreterSession;
namespace fs = std::filesystem;

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

std::string lower(std::string_view value) {
    std::string result(value);
    std::transform(result.begin(), result.end(), result.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return result;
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
            const auto candidate = root / ("penta-ml-training-" + std::to_string(nonce) + "-" +
                                           std::to_string(attempt));
            if (fs::create_directory(candidate)) {
                path = candidate;
                return;
            }
        }
        throw std::runtime_error("Unable to create isolated ML training test directory");
    }
    ~Scratch() {
        std::error_code ignored;
        fs::remove_all(path, ignored);
    }
    Scratch(const Scratch&) = delete;
    Scratch& operator=(const Scratch&) = delete;
    fs::path path;
};

class Checks {
public:
    explicit Checks(const fs::path& modules) {
        options.numericModuleDirectory = fs::absolute(modules);
        options.dataDirectory = scratch.path;
        options.allowFigures = false;
    }

    ExecutionResult success(std::string_view purpose, const ExecutionResult& result) {
        if (!result.ok()) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
        return result;
    }

    ExecutionResult run(std::string_view purpose, std::string_view source) {
        return success(purpose, penta::runtime::execute(source, {}, options));
    }

    void rejects(std::string_view purpose, std::string_view source,
                 std::initializer_list<std::string_view> expected) {
        failure(purpose, penta::runtime::execute(source, {}, options), expected);
    }

    void failure(std::string_view purpose, const ExecutionResult& result,
                 std::initializer_list<std::string_view> expected) {
        const auto includes = [&](const auto& messages) {
            return std::any_of(messages.begin(), messages.end(), [&](const auto& d) {
                const auto message = lower(d.message);
                const auto code = lower(d.code);
                return std::any_of(expected.begin(), expected.end(), [&](auto fragment) {
                    return code == fragment || message.find(fragment) != std::string::npos;
                });
            });
        };
        if (result.ok() || (!includes(result.runtimeDiagnostics) && !includes(result.analysis.diagnostics))) {
            report(result);
            throw std::runtime_error(std::string(purpose));
        }
        ++count;
    }

    Scratch scratch;
    ExecutionOptions options;
    unsigned int count = 0;
};

std::string deviceSource(std::string_view device, std::string_view body) {
    return "string test_device=\"" + std::string(device) + "\";\n" + std::string(body);
}

void analytic(Checks& checks, std::string_view device) {
    checks.run("Shared-weight analytic derivative, repeated gradients and exactly one SGD step",
               deviceSource(device, R"PENTA(
        function mltensor squared(mltensor input) { return mlmul(input,input); }
        function mltensor shared_loss(mltensor w) { return squared(mladd(w,w)); }
        mltensor initial=mltensor(3.0,options(device=test_device,dtype="float64"));
        record params=options(w=initial);
        record a=mlvaluegrad(@shared_loss,params,options());
        record b=mlvaluegrad(@shared_loss,params,options());
        mlsync(a.gradients.w);
        assert(mlinfo(a.loss).device==test_device && mlinfo(a.gradients.w).device==test_device);
        assert(mlinfo(a.gradients.w).dtype=="float64" && mlinfo(a.gradients.w).rank==0);
        assert(mlhost(a.loss,"scalar")==36 && mlhost(a.gradients.w,"scalar")==24);
        assert(mlhost(b.gradients.w,"scalar")==24 && a.used.w==1 && a.unused=="");
        record stepped=mlstep(params,b.gradients,options(optimizer="sgd",learning_rate=.1));
        assert(abs(mlhost(stepped.params.w,"scalar")-.6)<1e-12);
        assert(mlinfo(stepped.params.w).device==test_device);
        assert(mlhost(params.w,"scalar")==3);
    )PENTA"));
    checks.run("Input-dependent derivative agrees with independent central finite differences",
               deviceSource(device, R"PENTA(
        function mltensor objective(mltensor w,mltensor x) {
            mltensor v=mlmul(w,x);
            return mlmul(v,v);
        }
        mltensor w=mltensor(1.3,options(device=test_device,dtype="float64"));
        mltensor x=mltensor(.7,options(device=test_device,dtype="float64"));
        record gradient_result=mlvaluegrad(@objective,options(w=w),options(x=x));
        real step=.00001;
        real plus=((1.3+step)*.7)^2;
        real minus=((1.3-step)*.7)^2;
        assert(abs(mlhost(gradient_result.gradients.w,"scalar")-(plus-minus)/(2*step))<1e-8);
    )PENTA"));
    checks.run("Unused leaves and mathematically zero derivatives are distinguished",
               deviceSource(device, R"PENTA(
        function mltensor some_leaves(mltensor active,mltensor zero_leaf,mltensor unused_leaf) {
            return mladd(mlmul(active,active),mlscale(zero_leaf,0.0));
        }
        mltensor active=mltensor(3.0,options(device=test_device,dtype="float64"));
        mltensor zero_leaf=mltensor(2.0,options(device=test_device,dtype="float64"));
        mltensor unused_leaf=mltensor(9.0,options(device=test_device,dtype="float64"));
        record result=mlvaluegrad(@some_leaves,options(active=active,zero_leaf=zero_leaf,unused_leaf=unused_leaf),options());
        assert(result.used.active==1 && result.used.zero_leaf==1 && result.used.unused_leaf==0);
        assert(result.unused=="unused_leaf");
        assert(mlhost(result.gradients.active,"scalar")==6);
        assert(mlhost(result.gradients.zero_leaf,"scalar")==0);
    )PENTA"));
}

constexpr std::string_view affine = R"PENTA(
    function mltensor affine_model(mltensor x,mltensor w,mltensor bias) {
        return mladd(mlmatmul(x,w),bias);
    }
    rng(42);
    matrix observations=[-1.0;-.75;-.5;0;.5;.75;1.0]+.05*(rand(7,1)-.5);
    mltensor xs=mltensor(observations,options(device=test_device,dtype="float64"));
    mltensor ys=mltensor(2*observations-.5,options(device=test_device,dtype="float64"));
    mltensor w0=mltensor([0.0],options(device=test_device,dtype="float64"));
    mltensor bias0=mltensor(0.0,options(device=test_device,dtype="float64"));
    mlmodel initial=mlbuild(@affine_model,options(
        x=mlinput_like(xs,options(variable_batch=1)),w=mlparameter(w0),bias=mlparameter(bias0)));
)PENTA";

std::string cpuAffine(std::string_view tail) {
    return deviceSource("cpu", std::string(affine) + std::string(tail));
}


void modes(Checks& checks, std::string_view device) {
    checks.run("Evaluation mode remains independently differentiable",
               deviceSource(device, R"PENTA(
        function mltensor selection(mltensor w) {
            if (mlistraining()) { return mlmul(w,w); }
            else { return mlscale(w,5.0); }
        }
        mltensor w=mltensor(3.0,options(device=test_device,dtype="float64"));
        record parameters=options(w=w);
        record train=mlvaluegrad(@selection,parameters,options(),options(training=1));
        record eval=mlvaluegrad(@selection,parameters,options(),options(training=0));
        assert(mlhost(train.loss,"scalar")==9 && mlhost(train.gradients.w,"scalar")==6);
        assert(mlhost(eval.loss,"scalar")==15 && mlhost(eval.gradients.w,"scalar")==5);
    )PENTA"));
    checks.run("ReLU and reductions preserve gradient shape and resident device",
               deviceSource(device, R"PENTA(
        function mltensor rectified(mltensor w) { return mlsum(mlrelu(w)); }
        mltensor w=mltensor([-2.0;3.0],options(device=test_device,dtype="float64"));
        record result=mlvaluegrad(@rectified,options(w=w),options());
        assert(mlinfo(result.gradients.w).device==test_device);
        assert(mlinfo(result.gradients.w).shape==[2,1]);
        tensor gradient_result=mlhost(result.gradients.w,"tensor");
        assert(gradient_result(1,1)==0 && gradient_result(2,1)==1);
    )PENTA"));
    checks.rejects("A vector cannot serve as a scalar automatic differentiation objective",
                   deviceSource(device, R"PENTA(
        function mltensor vector_loss(mltensor w) { return w; }
        mltensor w=mltensor([2.0;3.0],options(device=test_device,dtype="float64"));
        record invalid=mlvaluegrad(@vector_loss,options(w=w),options());
    )PENTA"), {"rank", "scalar"});
}

void fits(Checks& checks) {
    checks.run("Seeded affine fit, short final batches, held-out loss and independent snapshots",
               cpuAffine(R"PENTA(
        mltensor vx=mltensor([-.125;.125],options(device=test_device,dtype="float64"));
        mltensor vy=mltensor([-.75;-.25],options(device=test_device,dtype="float64"));
        mltensor initial_prediction=mlpredict(initial,options(x=xs));
        real initial_error=mlhost(mlmse(initial_prediction,ys),"scalar");
        record first=mlfit(initial,options(x=xs),ys,options(epochs=55,batch_size=3,
            seed=123,shuffle=1,optimizer="sgd",learning_rate=.12,
            validation_inputs=options(x=vx),validation_targets=vy,loss="mse"));
        record second=mlfit(initial,options(x=xs),ys,options(epochs=55,batch_size=3,
            seed=123,shuffle=1,optimizer="sgd",learning_rate=.12,loss="mse"));
        assert(first.steps==165 && first.epochs==55 && first.final_loss<1e-7);
        assert(first.validation_loss<1e-7 && first.training_metrics.mse<1e-7);
        mltensor predicted=mlpredict(first.model,options(x=xs));
        mltensor other=mlpredict(second.model,options(x=xs));
        assert(mlhost(mlmse(predicted,ys),"scalar")<1e-7 && initial_error>1.0);
        assert(mlhost(mlmse(predicted,other),"scalar")<1e-24);
        assert(mlhost(mlmse(initial_prediction,mlpredict(initial,options(x=xs))),"scalar")==0);
        record original=mlparams(initial);
        assert(mlhost(mlsum(original.w),"scalar")==0 && mlhost(original.bias,"scalar")==0);
        mlsave(first.model,"affine.model.json");
        mlmodel loaded=mlload(@affine_model,"affine.model.json",options(device="cpu"));
        assert(mlhost(mlmse(predicted,mlpredict(loaded,options(x=xs))),"scalar")<1e-24);
    )PENTA"));
    require(fs::is_regular_file(checks.options.dataDirectory / "affine.model.json"),
            "Model save did not produce the requested file.");
    checks.run("Resuming Adam inside a shuffled epoch matches uninterrupted training on CPU",
               cpuAffine(R"PENTA(
        record uninterrupted=mlfit(initial,options(x=xs),ys,options(epochs=8,batch_size=3,
            seed=777,shuffle=1,optimizer="adam",learning_rate=.08,loss="mse"));
        record partial=mlfit(initial,options(x=xs),ys,options(epochs=8,batch_size=3,
            seed=777,shuffle=1,optimizer="adam",learning_rate=.08,loss="mse",
            max_steps=4,checkpoint="partial.checkpoint.json"));
        assert(partial.steps==4 && partial.steps<uninterrupted.steps);
        mlmodel restart=mlload(@affine_model,"partial.checkpoint.json",options(device="cpu"));
        record resumed=mlfit(restart,options(x=xs),ys,options(epochs=8,batch_size=3,
            seed=777,shuffle=1,optimizer="adam",learning_rate=.08,loss="mse"));
        assert(uninterrupted.steps==24 && resumed.steps==24);
        mltensor full_prediction=mlpredict(uninterrupted.model,options(x=xs));
        mltensor resumed_prediction=mlpredict(resumed.model,options(x=xs));
        assert(mlhost(mlmse(full_prediction,resumed_prediction),"scalar")<1e-24);
    )PENTA"));
    checks.rejects("Rank-mismatched targets are rejected before broadcasting",
                   cpuAffine(R"PENTA(
        mltensor ys_flat=mlreshape(ys,[7]);
        record bad=mlfit(initial,options(x=xs),ys_flat,options(epochs=1,batch_size=3,loss="mse"));
    )PENTA"), {"shape", "rank", "broadcast"});
    checks.rejects("Fixed feature dimension is respected even for a variable sample extent",
                   cpuAffine(R"PENTA(
        mltensor wrong_columns=mltensor([1,2;3,4],options(device=test_device,dtype="float64"));
        mltensor bad=mlpredict(initial,options(x=wrong_columns));
    )PENTA"), {"shape", "feature", "extent", "dimension"});
    checks.rejects("A valid but different callback cannot replace saved architecture",
                   cpuAffine(R"PENTA(
        function mltensor wrong_model(mltensor x,mltensor w,mltensor bias) {
            return mlscale(mladd(mlmatmul(x,w),bias),2.0);
        }
        mlmodel bad=mlload(@wrong_model,"affine.model.json",options(device="cpu"));
    )PENTA"), {"fingerprint", "architecture", "source", "schema"});
    checks.rejects("Every declared model input needs a matching named binding",
                   cpuAffine(R"PENTA(
        mlmodel incomplete=mlbuild(@affine_model,options(
            x=mlinput_like(xs,options(variable_batch=1)),ww=mlparameter(w0),bias=mlparameter(bias0)));
    )PENTA"), {"binding", "missing", "unknown", "surplus"});
    checks.rejects("ML callbacks cannot hide an implicit host read or synchronization",
                   cpuAffine(R"PENTA(
        function mltensor bad_callback(mltensor x) {
            mlsync(x);
            return x;
        }
        mlmodel bad=mlbuild(@bad_callback,options(x=mlinput_like(xs,options(variable_batch=1))));
    )PENTA"), {"unsupported", "mlsync", "differentiable", "training", "trainable"});
}

void custom(Checks& checks, std::string_view device) {
    checks.run("Nonlinear helper, custom scalar loss, logits loss and native training",
               deviceSource(device, R"PENTA(
        function mltensor smooth_activation(mltensor hidden) { return mltanh(hidden); }
        function mltensor nonlinear(mltensor x,mltensor gain) {
            return smooth_activation(mlmul(x,gain));
        }
        function mltensor custom_loss(mltensor prediction,mltensor target) {
            mltensor residual=mlsub(prediction,target);
            return mlmean(mlmul(residual,residual));
        }
        mltensor rows=mltensor([-1.0;-.5;0;.5;1.0],options(device=test_device,dtype="float64"));
        mltensor label=mltanh(mlscale(rows,1.4));
        mltensor gain=mltensor(.2,options(device=test_device,dtype="float64"));
        mlmodel init=mlbuild(@nonlinear,options(x=mlinput_like(rows,options(variable_batch=1)),
            gain=mlparameter(gain)));
        mltensor prediction=mlpredict(init,options(x=rows));
        real before=mlhost(custom_loss(prediction,label),"scalar");
        record done=mlfit(init,options(x=rows),label,options(epochs=30,batch_size=2,
            learning_rate=.13,optimizer="adam",seed=12,shuffle=1,loss=@custom_loss));
        mltensor fitted=mlpredict(done.model,options(x=rows));
        assert(mlinfo(fitted).device==test_device && done.steps==90);
        assert(mlhost(custom_loss(fitted,label),"scalar")<before*.03);
        mltensor logits=mltensor([1000.0;-1000.0],options(device=test_device,dtype="float64"));
        mltensor binary=mltensor([1.0;0.0],options(device=test_device,dtype="float64"));
        assert(mlhost(mlbce_logits(logits,binary),"scalar")<1e-12);
    )PENTA"));
}

template<class Predicate> bool waitFor(Predicate ready) {
    const auto end = std::chrono::steady_clock::now() + 20s;
    do {
        if (ready()) return true;
        std::this_thread::sleep_for(5ms);
    } while (std::chrono::steady_clock::now() < end);
    return false;
}

void background(Checks& checks) {
    InterpreterSession session;
    auto execution = checks.options;
    execution.backgroundJobs = std::make_shared<BackgroundJobs>();
    checks.success("Submit ordinary background training through the interpreter", session.runCell(
        cpuAffine(R"PENTA(
        function record short_fit(mlmodel base,mltensor data,mltensor target) {
            return mlfit(base,options(x=data),target,options(epochs=2,
                batch_size=3,seed=12,shuffle=1,learning_rate=.05,checkpoint="background.checkpoint.json"));
        }
        owned_fit=background(@short_fit,initial,xs,ys);
        )PENTA"), {}, execution));
    checks.success("Await typed result, inspect the background handle and reuse returned model", session.runCell(R"PENTA(
        record complete=await(owned_fit,options(timeout=20));
        assert(taskinfo(owned_fit).state=="succeeded");
        assert(complete.steps==6);
        mltensor predicted=mlpredict(complete.model,options(x=xs));
        assert(mlhost(mlmse(predicted,ys),"scalar")<2);
    )PENTA", {}, execution));
    require(fs::is_regular_file(execution.dataDirectory / "background.checkpoint.json"),
            "Completed background job made no checkpoint.");
    const auto completed = execution.backgroundJobs->snapshots();
    require(completed.size() == 1 && completed.front().typedResult &&
            completed.front().typedResult->find("background.checkpoint.json") != std::string::npos &&
            completed.front().typedResult->find("training_metrics") != std::string::npos &&
            completed.front().typedResult->find("\"model\"") == std::string::npos,
            "Background history should retain metrics and a checkpoint rather than the model.");

    checks.success("Start a second fit that can be cancelled after a committed batch", session.runCell(R"PENTA(
        function record long_fit(mlmodel base,mltensor data,mltensor target) {
            return mlfit(base,options(x=data),target,options(epochs=900,
                batch_size=1,seed=9,shuffle=1,optimizer="adam",learning_rate=.01,
                checkpoint="cancelled.checkpoint.json"));
        }
        to_cancel=background(@long_fit,initial,xs,ys);
    )PENTA", {}, execution));
    const auto checkpoint = execution.dataDirectory / "cancelled.checkpoint.json";
    const auto jobs = execution.backgroundJobs;
    require(waitFor([&] {
        const auto rows = jobs->snapshots();
        return rows.size() == 2 && rows.back().telemetry.workItemsSucceeded >= 1 &&
               fs::is_regular_file(checkpoint);
    }), "Fit never committed its first completed batch.");
    checks.success("Request background training cancellation with the Studio language",
                   session.runCell("assert(cancel(to_cancel)==1);", {}, execution));
    require(waitFor([&] { return jobs->snapshots().back().state == "cancelled"; }),
            "Background fit did not enter the cancelled state.");
    checks.success("A cancelled job leaves a reloadable checkpoint and can continue a complete batch",
                   session.runCell(R"PENTA(
        assert(taskinfo(to_cancel).state=="cancelled");
        mlmodel restart=mlload(@affine_model,"cancelled.checkpoint.json",options(device="cpu"));
        record continuation=mlfit(restart,options(x=xs),ys,options(epochs=900,
            batch_size=1,seed=9,shuffle=1,optimizer="adam",learning_rate=.01,max_steps=1));
        assert(continuation.steps>=2);
        record original=mlparams(initial);
        assert(mlhost(mlsum(original.w),"scalar")==0 && mlhost(original.bias,"scalar")==0);
    )PENTA", {}, execution));
}

void remap(Checks& checks) {
    checks.run("A CPU checkpoint remaps to CUDA and the trained CUDA snapshot remaps to CPU",
               cpuAffine(R"PENTA(
        record first=mlfit(initial,options(x=xs),ys,options(epochs=3,batch_size=3,seed=17,
            shuffle=1,optimizer="adam",learning_rate=.07,checkpoint="remap.checkpoint.json"));
        mlmodel moved=mlload(@affine_model,"remap.checkpoint.json",options(device="cuda:0"));
        mltensor device_x=mlto(xs,"cuda:0");
        mltensor device_y=mlto(ys,"cuda:0");
        mltensor initial_gpu=mlpredict(moved,options(x=device_x));
        assert(mlinfo(initial_gpu).device=="cuda:0");
        mltensor initial_cpu=mlpredict(first.model,options(x=xs));
        assert(mlhost(mlmse(mlto(initial_gpu,"cpu"),initial_cpu),"scalar")<1e-24);
        record continued=mlfit(moved,options(x=device_x),device_y,options(epochs=4,batch_size=3,seed=17,
            shuffle=1,optimizer="adam",learning_rate=.07));
        assert(continued.steps==12);
        mlsave(continued.model,"trained-on-gpu.model.json");
        mlmodel stored=mlload(@affine_model,"trained-on-gpu.model.json",options(device="cpu"));
        mltensor after=mlpredict(stored,options(x=xs));
        assert(mlinfo(after).device=="cpu");
        assert(mlhost(mlmse(after,mlto(mlpredict(continued.model,options(x=device_x)),"cpu")),"scalar")<1e-24);
    )PENTA"));
}

void core(Checks& checks) {
    const auto result = penta::runtime::execute(cpuAffine(R"PENTA(
        mltensor prediction=mlpredict(initial,options(x=xs));
    )PENTA"), {}, checks.options);
    require(result.analysis.ok(), "The OFF profile must recognise and check training syntax.");
    checks.failure("Starting an ML calculation must report the absent provider", result,
                   {"r2780", "optional ml", "provider"});
}

bool usableCuda(Checks& checks) {
    const auto result = checks.run("Detect available CUDA devices", "display(mldevices().cuda_count);");
    require(result.output.size() == 1, "CUDA check returned an unexpected result");
    return result.output.front() != "0";
}
} // namespace

int main(int argc, char** argv) {
    if (argc != 3) {
        std::cerr << "Usage: penta_ml_training_language_tests core|cpu|cuda|cuda-optional <modules-directory>\n";
        return 2;
    }
    try {
        const std::string mode = argv[1];
        Checks checks(argv[2]);
        if (mode == "core") core(checks);
        else if (mode == "cpu") {
            analytic(checks, "cpu");
            modes(checks, "cpu");
            fits(checks);
            custom(checks, "cpu");
            background(checks);
        } else if (mode == "cuda" || mode == "cuda-optional") {
            if (!usableCuda(checks)) {
                if (mode == "cuda") throw std::runtime_error("Strict training acceptance requires usable CUDA");
                std::cout << "SKIP: no usable CUDA device\n";
                return 77;
            }
            analytic(checks, "cuda:0");
            modes(checks, "cuda:0");
            custom(checks, "cuda:0");
            remap(checks);
        } else throw std::runtime_error("Unknown ML training regression mode: " + mode);
        std::cout << "PASS " << checks.count << " ML training language checks (" << mode << ")\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "FAIL: " << error.what() << '\n';
        return 1;
    }
}
