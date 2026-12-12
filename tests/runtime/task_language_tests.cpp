#include "runtime/interpreter.hpp"
#include "runtime/data_io.hpp"
#include "runtime/help_catalog.hpp"
#include "runtime/task_scheduler.hpp"

#include <chrono>
#include <condition_variable>
#include <iostream>
#include <filesystem>
#include <mutex>
#include <set>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
using namespace penta::runtime;

void require(bool test,std::string_view message) {
    if(!test)throw std::runtime_error(std::string(message));
}
void check(const ExecutionResult& result) {
    if(result.ok())return;
    for(const auto& diagnostic:result.analysis.diagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    for(const auto& diagnostic:result.runtimeDiagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    throw std::runtime_error("Language execution failed.");
}
void concurrentEvaluators() {
    if(tasks::Scheduler::instance().workerCount()<2)return;
    std::condition_variable released;
    std::mutex mutex;
    std::set<std::uint64_t> taskIds;
    std::set<std::thread::id> threadIds;
    ExecutionOptions options;
    options.taskEvaluatorProbe=[&](auto id,auto body,std::string_view function){
        if(function!="calculation")return;
        std::unique_lock lock(mutex);
        require(body.length>0,"Probe lost its source span.");
        taskIds.insert(id);
        threadIds.insert(std::this_thread::get_id());
        released.notify_all();
        require(released.wait_for(lock,std::chrono::seconds(5),[&]{return taskIds.size()==2;}),
                "Two language evaluators did not reach the same rendezvous.");
    };
    check(execute(R"(
        function integer calculation(integer n){
            integer total=0;
            for (m=1:n){total=total+m*m;}
            return total;
        }
        first=spawn(@calculation,3);
        second=spawn(@calculation,4);
        assert(await(first)==14 && await(second)==30);
    )",{},options));
    require(threadIds.size()==2,"Expected two worker contexts.");
}
const char* pipeline=R"(
    function integer produce(channel<integer> pipe){
        for (n=1:12){assert(send(pipe,n)=="success");}
        close_channel(pipe);
        return 12;
    }
    function integer consume(channel<integer> pipe){
        integer total=0;
        for (n=1:12){
            record item=receive(pipe);
            assert(item.obtained==1 && item.value==n);
            total=total+item.value;
        }
        record done=receive(pipe);
        assert(done.state=="closed" && done.obtained==0);
        return total;
    }
    taskgroup {
        route=channel(1,0);
        producer=spawn(@produce,route);
        consumer=spawn(@consume,route);
        assert(await(consumer)==78 && await(producer)==12);
    }
)";
void languageContracts() {
    check(execute(R"(
        function integer recursive(integer n) {
            if(n==0){return 1;}
            sub=spawn(@recursive,n-1);
            return 2*await(sub);
        }
        function integer twice(integer n){return 2*n;}
        root_task=spawn(@recursive,7);
        tail_task=task_then(root_task,@twice);
        assert(await(tail_task)==256 && await(root_task)==128);
        assert(await(root_task)==128 && taskinfo(root_task).state=="succeeded");
        work=parmap(@twice,5:-2:1,options(workers=1,schedule="guided",grain=1));
        assert(parcount(work)==3 && parat(work,1)==10 && parat(work,3)==2);
        matrix out=zeros(1,7);
        parfor (n=7:-2:1,options(workers=1,schedule="dynamic",grain=2)){
            if(n==3){continue;}
            out(n)=n*n;
        }
        assert(out(1)==1 && out(3)==0 && out(7)==49);
    )"));
    check(execute(pipeline));
    check(execute(R"(
        function real stream(integer n) {return rand()+n;}
        small=parmap(@stream,1:9,options(workers=1,seed=19,schedule="static",grain=1));
        large=parmap(@stream,1:9,options(workers=2,seed=19,schedule="guided",grain=4));
        assert(parvalues(small)==parvalues(large));
        matrix grid=zeros(5,6);
        parfor (n=1:5,options(workers=2,grain=2)){grid(n,2:2:6)=[n,n*n,n+1];}
        assert(grid(3,1)==0 && grid(3,4)==9 && grid(5,6)==6);
        matrix rectangle=zeros(3,4);
        parfor (r=1:3,options(workers=2,collapse=2)) {
            for (c=1:4) {rectangle(r,c)=100*r+c;}
        }
        assert(rectangle(3,4)==304 && rectangle(1,4)==104);
        record bins=parhistogram([0,1,1,2,3,4,5],[1,2,3,4],options(workers=2));
        assert(bins.included==5 && bins.excluded==2 && bins.counts(1)==2 && bins.counts(3)==2);
        flag=atomic(0,options(boolean=1));
        assert(atomic_exchange(flag,1)==0 && atomic_load(flag)==1);
        assert(atomic_compare_exchange(flag,1,0).exchanged==1 && atomic_load(flag)==0);
    )"));
    const auto invalid=execute(R"(
        matrix out=zeros(1,2);
        parfor (n=1:2){out(1)=n;}
    )");
    require(!invalid.ok(),"Overlapping parfor output should fail.");
    ExecutionOptions small;
    small.maxParallelRows=2;
    const auto quota=execute(R"(
        function integer square(integer n){return n*n;}
        batch=parmap(@square,1:3,options(workers=1));
    )",{},small);
    require(quota.status==ExecutionStatus::RuntimeError,"Aggregate task quota was not enforced.");
}
void requireFailure(const ExecutionResult& result,std::string_view code) {
    if(result.status==ExecutionStatus::RuntimeError&&!result.runtimeDiagnostics.empty()&&
       result.runtimeDiagnostics.front().code==code)return;
    for(const auto& diagnostic:result.analysis.diagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    for(const auto& diagnostic:result.runtimeDiagnostics)std::cerr<<diagnostic.code<<": "<<diagnostic.message<<'\n';
    throw std::runtime_error("Expected runtime diagnostic "+std::string(code));
}

void aggregateLimits() {
    constexpr auto body=R"(
        function integer calculate(integer n) {
            integer result=0;
            for (m=1:200) { result=result+n*m; }
            return result;
        }
    )";
    const std::string single=std::string(body)+R"(
        batch=parmap(@calculate,1:1,options(workers=1));
        assert(parat(batch,1)==20100);
    )";
    const std::string combined=std::string(body)+R"(
        function integer nested_work(integer n) {
            nested_batch=parmap(@calculate,n:n,options(workers=1));
            return parat(nested_batch,1);
        }
        batch=parmap(@nested_work,1:2,options(workers=2));
        assert(parat(batch,2)==40200);
    )";
    const auto reference=execute(single);
    check(reference);
    check(execute(combined));
    ExecutionOptions limited;
    limited.maxOperations=reference.operations+reference.operations/3;
    check(execute(single,{},limited));
    requireFailure(execute(combined,{},limited),"R1005");
    check(execute(single,{},limited));

    constexpr auto output=R"(
        function integer emit_text(integer n) {
            display("This output fits the task's individual limit but not the combined output budget.");
            return n;
        }
    )";
    limited={};
    limited.maxOutputBytes=120;
    check(execute(std::string(output)+"single_job=spawn(@emit_text,1);assert(await(single_job)==1);",{},limited));
    const auto aggregateOutput=execute(std::string(output)+
        "jobs=parmap(@emit_text,1:2,options(workers=2));",{},limited);
    requireFailure(aggregateOutput,"R1010");
    const auto collected=execute(std::string(output)+
        "jobs=parmap(@emit_text,1:2,options(workers=2,error=\"collect\"));",{},limited);
    requireFailure(collected,"R1010");
}


void aggregateNativeWork() {
    const auto base=std::filesystem::canonical(std::filesystem::temp_directory_path());
    const auto folder=base/("penta-native-work-quota-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    require(std::filesystem::create_directory(folder),"Could not create an isolated native test cache.");
    struct Cleanup {
        std::filesystem::path base,folder;
        ~Cleanup() {
            std::error_code error;
            const auto resolved=std::filesystem::canonical(folder,error);
            if(!error&&resolved==folder&&resolved.parent_path()==base)
                std::filesystem::remove_all(resolved,error);
        }
    } cleanup{base,folder};
    ExecutionOptions options;
    options.dataDirectory=folder;
    options.odeCacheDirectory=folder/"odes";
    struct Example {
        std::string source;
        std::string callback;
        std::string expectation;
    };
    const std::vector<Example> examples{
        {R"(
            native function real native_value(real amount) {
                real intermediate=amount*amount;
                return intermediate+0.25;
            }
            function real native_entry(integer ordinal) {
                return native_value(ordinal*0.0+3.0);
            }
        )","native_entry","parat(batch,1)==9.25"},
        {R"(
            function real simulate(integer ordinal) {
                ode tiny_model(t,real x;real rate) {
                    x'=-rate*x;
                }
                solution solved=odesolve(tiny_model,x=1.0,rate=ordinal*0.0+1.0,t0=0.0,t1=0.2,
                    sample_step=0.1,method="bdf");
                return solved.x(end);
            }
        )","simulate","abs(parat(batch,1)-exp(-0.2))<1e-5"}
    };
    for(const auto& example:examples) {
        const auto makeScript=[&](int items) {
            return example.source+"batch=parmap(@"+example.callback+",1:"+std::to_string(items)+
                ",options(workers=2));assert("+example.expectation+");";
        };
        const auto single=makeScript(1);
        const auto combined=makeScript(2);
        options.maxNativeOperations=1024;
        check(execute(single,{},options));
        check(execute(combined,{},options));
        // Derive one item's actual threshold from the backend, which can
        // choose a different but deterministic RHS evaluation count per build.
        std::uint64_t low=0,high=options.maxNativeOperations;
        while(low<high) {
            options.maxNativeOperations=low+(high-low)/2;
            const auto result=execute(single,{},options);
            if(result.ok())high=options.maxNativeOperations;
            else {
                requireFailure(result,"R1005");
                low=options.maxNativeOperations+1;
            }
        }
        require(low>0,"Native work must consume a positive number of quota units.");
        options.maxNativeOperations=low;
        check(execute(single,{},options));
        requireFailure(execute(combined,{},options),"R1005");
        check(execute(single,{},options));
    }
}

void guardAndPermitReuse() {
    InterpreterSession session;
    check(session.submit(R"(
        function integer write_and_fail(guard lease,shared<integer> value) {
            assert(shared_set(value,lease,21)==1);
            error("release the guard on unwind");
            return 0;
        }
        function integer read_committed(guard lease,shared<integer> value) {
            return shared_get(value,lease);
        }
        function integer permit_value() { return 9; }
        function integer scoped_return() {
            taskgroup { pending=spawn(@permit_value); return 8; }
        }
        function integer permit_failure() { error("release the permit on unwind"); return 0; }
        gate=mutex();
        value_box=shared(gate,0);
        room=semaphore(1);
    )"));
    requireFailure(session.submit("with_lock(gate,@write_and_fail,value_box);"),"R1923");
    check(session.submit("assert(with_lock(gate,@read_committed,value_box)==21);"));
    requireFailure(session.submit("with_permit(room,@permit_failure);"),"R1923");
    check(session.submit("assert(with_permit(room,@permit_value)==9);assert(scoped_return()==8);"));
}

void backgroundCancellationAndFrames() {
    auto jobs=std::make_shared<BackgroundJobs>();
    InterpreterSession session;
    ExecutionOptions execution;
    execution.backgroundJobs=jobs;
    const auto waitFor=[&](const std::function<bool(const std::vector<BackgroundJobSnapshot>&)>& ready){
        return tasks::waitUntil([&]{return ready(jobs->snapshots());},{},
            tasks::Clock::now()+std::chrono::seconds(5))==tasks::WaitStatus::Ready;
    };
    check(session.runCell(R"(
        function integer blocked_send(channel<integer> destination) {
            string outcome=send(destination,9);
            return 9;
        }
        function integer blocked_receive(channel<integer> source_queue) {
            record delivery=receive(source_queue);
            return delivery.value;
        }
        full_queue=channel(1,0);
        empty_queue=channel(1,0);
        assert(try_send(full_queue,6)=="success");
        sending=background(@blocked_send,full_queue);
        receiving=background(@blocked_receive,empty_queue);
    )",{},execution));
    require(waitFor([](const auto& rows){
        return rows.size()==2&&rows.front().state=="suspended"&&rows.back().state=="suspended";
    }),"Both channel jobs must suspend under backpressure.");
    requireFailure(session.runCell("await(receiving,options(timeout=0));",{},execution),"R2704");
    require(jobs->snapshots().back().state=="suspended","An await timeout cancelled or resumed the job.");
    require(jobs->cancel(jobs->snapshots().front().id),"Cancelled send was not requested.");
    require(waitFor([](const auto& rows){return rows.front().state=="cancelled";}),"The blocked send did not cancel.");
    require(jobs->snapshots().back().state=="suspended","Scoped cancellation affected an unrelated receiving job.");
    check(session.runCell(R"(
        assert(try_receive(full_queue).value==6);
        assert(try_receive(full_queue).state=="would_block");
        assert(try_send(empty_queue,12)=="success");
        assert(await(receiving)==12);
    )",{},execution));

    std::string original=R"(
        function integer inner_failure(event release) {
            assert(event_wait(release)=="success");
            error("source retained after submission");
            return 0;
        }
        function integer outer_failure(event release) {
            return inner_failure(release);
        }
        release_failure=event();
        failed_job=background(@outer_failure,release_failure);
    )";
    const auto frozen=original;
    penta::language::AnalysisOptions source;
    source.sourceIdentity="original-background-source.p";
    check(session.runCell(original,source,execution));
    original.assign("The launcher now owns different source bytes.");
    check(session.runCell("event_set(release_failure);",{},execution));
    const auto result=session.runCell("await(failed_job);",{},execution);
    requireFailure(result,"R1923");
    const auto& diagnostic=result.runtimeDiagnostics.front();
    require(diagnostic.message.find("source retained after submission")!=std::string::npos&&diagnostic.frames.size()==2,
        "The nested job lost its original diagnostic and call stack.");
    require(diagnostic.frames.front().function=="inner_failure"&&diagnostic.frames.back().function=="outer_failure",
        "The nested job diagnostic lost function ordering.");
    for(const auto& frame:diagnostic.frames) {
        require(frame.sourceIdentity==source.sourceIdentity&&frame.source&&*frame.source==frozen&&
            frame.span.offset<frozen.size()&&!frame.sourceHash.empty(),"A retained frame lost its original source or span.");
    }
}


void cancellationLifecycle() {
    if(tasks::Scheduler::instance().workerCount()==1) {
        std::atomic_bool entered=false;
        ExecutionOptions options;
        options.taskEvaluatorProbe=[&](auto,auto,const std::string& function){
            if(function=="should_not_start")entered.store(true);
        };
        check(execute(R"(
            function integer should_not_start() { return 75; }
            queued=spawn(@should_not_start);
            assert(cancel(queued)==1);
        )",{},options));
        require(!entered.load(),"A task cancelled before its first compute slot entered its callback.");
    }

    auto jobs=std::make_shared<BackgroundJobs>();
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=jobs;
    options.maxOperations=1000000000;
    std::atomic_bool reachedLoop=false;
    std::atomic_bool reachedNestedWait=false;
    options.taskEvaluatorProbe=[&](auto,auto,const std::string& function){
        if(function=="cancel_here")reachedLoop.store(true);
        if(function=="nested_waiter")reachedNestedWait.store(true);
        tasks::notify();
    };
    const auto waitFor=[](const std::function<bool()>& ready){
        return tasks::waitUntil(ready,{},tasks::Clock::now()+std::chrono::seconds(5))==tasks::WaitStatus::Ready;
    };
    check(session.runCell(R"(
        function void cancel_here() { return; }
        function integer interrupt_at_statement_boundary() {
            integer count=0;
            while (1) {
                count=count+1;
                if (count==32) { cancel_here(); }
            }
            return count;
        }
        long_job=background(@interrupt_at_statement_boundary);
    )",{},options));
    require(waitFor([&]{return reachedLoop.load();}),"The ordinary job did not reach a statement inside the loop.");
    const auto longJob=jobs->snapshots().front().id;
    require(jobs->cancel(longJob),"Cancellation could not be requested for a running ordinary loop.");
    require(waitFor([&]{return jobs->snapshots().front().state=="cancelled";}),
        "The ordinary loop ignored cancellation at a statement boundary.");
    check(session.runCell(R"(
        function integer nested_waiter(event gate) {
            assert(event_wait(gate)=="success");
            return 11;
        }
        function integer parent_waiter(event gate) {
            leaf=spawn(@nested_waiter,gate);
            return await(leaf);
        }
        opened=event();
        nested_job=background(@parent_waiter,opened);
    )",{},options));
    require(waitFor([&]{return reachedNestedWait.load()&&jobs->snapshots().back().state=="suspended";}),
        "The child did not enter its callback while its parent awaited it.");
    require(jobs->cancel(jobs->snapshots().back().id),"Cancellation request did not reach the parent task.");
    require(waitFor([&]{return jobs->snapshots().back().state=="cancelled";}),
        "Nested cancellation did not drain the waiting child.");
    check(session.runCell("assert(1+1==2);",{},options));
}

void interruptedCheckpointReplay() {
    const auto temp=std::filesystem::temp_directory_path()/("penta-checkpoint-interruption-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(temp);
    struct Cleanup {
        std::filesystem::path folder;
        ~Cleanup(){
            std::error_code error;
            std::filesystem::remove(folder/"resume.json",error);
            std::filesystem::remove(folder/"resume.json.lock",error);
            std::filesystem::remove(folder,error);
        }
    } cleanup{temp};
    constexpr auto source=R"(
        function rational point(integer n) {return rational(n)/rational(3*n+1);}
        batch=parcheckpoint(@point,1:6,"resume.json",options(workers=1,schedule="static",grain=1,seed=55));
        assert(parat(batch,1)==rational("1/4") && parat(batch,6)==rational("6/19"));
    )";
    ExecutionOptions options;
    options.dataDirectory=temp;
    options.cancellation=std::make_shared<std::atomic_bool>();
    std::atomic_int attempts{0};
    options.taskEvaluatorProbe=[&](auto,auto,const std::string& name){
        if(name=="point"&&attempts.fetch_add(1)==1) {
            options.cancellation->store(true);
            tasks::notify();
        }
    };
    const auto interrupted=execute(source,{},options);
    require(interrupted.status==ExecutionStatus::Cancelled&&attempts==2,
        "The interruption must stop the second item after the first window commits.");
    require(std::filesystem::exists(temp/"resume.json"),"An interruption lost the checkpoint's prior atomic commit.");
    attempts.store(0);
    options.cancellation.reset();
    options.taskEvaluatorProbe=[&](auto,auto,const std::string& name){if(name=="point")++attempts;};
    check(execute(source,{},options));
    require(attempts==5,"Resume repeated a committed exact item or lost an unfinished item.");
    check(execute(source,{},options));
    require(attempts==5,"A second resume repeated a fully committed batch.");
}

void nestedCollections() {
    check(execute(R"(
        function integer squared(integer n) { return n*n; }
        function integer nested(integer first) {
            batch=parmap(@squared,first:2:(first+4),options(workers=2,schedule="static"));
            return parat(batch,1)+parat(batch,2)+parat(batch,3);
        }
        serial=parmap(@nested,1:6,options(workers=1));
        concurrent=parmap(@nested,1:6,options(workers=2));
        assert(parvalues(serial)==parvalues(concurrent));
        for (n=1:6) {
            assert(parat(concurrent,n)==n*n+(n+2)*(n+2)+(n+4)*(n+4));
        }
        matrix output=zeros(2,5);
        parfor (row=1:2,options(workers=2)) {
            matrix scratch=zeros(1,5);
            parfor (col=1:5,options(workers=2,grain=2)) {
                scratch(col)=row+2*col;
            }
            output(row,:)=scratch;
        }
        assert(output==[3,5,7,9,11;4,6,8,10,12]);
    )"));
}

void immutableCapture() {
    check(execute(R"(
        function real read_sample(event release,matrix samples,integer offset) {
            assert(event_wait(release)=="success");
            return samples(1)+offset;
        }
        gate=event();
        matrix original=[7,11];
        matrix alias=original;
        record payload=options(coordinates=options(samples=original),offset=3);
        callback captured=@(event signal)=>read_sample(signal,payload.coordinates.samples,payload.offset);
        job=spawn(captured,gate);
        alias(1)=100;
        original(1)=200;
        payload=options(coordinates=options(samples=alias),offset=300);
        event_set(gate);
        assert(await(job)==10);
        assert(alias(1)==100 && original(1)==200 && payload.coordinates.samples(1)==100);
    )"));
}

void futureOrderingAndConsumers() {
    check(execute(R"(
        function integer held(event gate) {
            assert(event_wait(gate)=="success");
            return 41;
        }
        function integer independent() { return 7; }
        function integer consume(future<integer> pending) { return await(pending)+1; }
        function [integer,real] pair_value(integer n) { return n, 1.25; }
        function void done() { return; }
        event gate=event();
        first=spawn(@held,gate);
        second=spawn(@independent);
        assert(await_any(first,second)==2);
        left=spawn(@consume,first);
        right=spawn(@consume,first);
        event_set(gate);
        [integer a,integer b]=await_all(left,right);
        assert(a==42 && b==42 && await(first)==41);
        pair_job=spawn(@pair_value,9);
        [integer count,real weight]=await(pair_job);
        assert(count==9 && weight==1.25);
        empty=spawn(@done);
        continuation=task_then(empty,@independent);
        assert(await(continuation)==7);
    )"));
}

void twoProducerChannel() {
    check(execute(R"(
        function integer produce(channel<integer> pipe,integer offset) {
            for (n=1:15){assert(send(pipe,offset+n)=="success");}
            return 15;
        }
        function integer consume(channel<integer> pipe) {
            integer left=0;
            integer right=0;
            for (n=1:30) {
                record item=receive(pipe);
                assert(item.obtained==1);
                if (item.value>100) {
                    right=right+1;
                    assert(item.value==100+right);
                } else {
                    left=left+1;
                    assert(item.value==left);
                }
            }
            record last=receive(pipe);
            assert(last.state=="closed" && last.obtained==0);
            return left+right;
        }
        taskgroup {
            queue=channel(2,0);
            a=spawn(@produce,queue,0);
            b=spawn(@produce,queue,100);
            c=spawn(@consume,queue);
            assert(await(a)==15 && await(b)==15);
            assert(close_channel(queue)==1);
            assert(send(queue,80)=="closed" && try_send(queue,82)=="closed");
            assert(await(c)==30);
        }
    )"));
}

void conditionPredicates() {
    check(execute(R"(
        function integer wait_ready(guard lease,condition changed,shared<integer> ready,channel<integer> reports){
            while (shared_get(ready,lease)==0) {
                assert(try_send(reports,1)=="success");
                assert(condition_wait(changed,lease)=="success");
            }
            return shared_get(ready,lease);
        }
        function integer observe(mutex gate,condition changed,shared<integer> ready,channel<integer> reports) {
            return with_lock(gate,@wait_ready,changed,ready,reports);
        }
        function integer publish(guard lease,condition changed,shared<integer> ready,integer value) {
            assert(shared_set(ready,lease,value)==1);
            condition_notify(changed,1);
            return shared_get(ready,lease);
        }
        function integer expired(guard lease,condition changed,shared<integer> ready) {
            assert(condition_wait(changed,lease,options(timeout=0))=="timeout");
            assert(shared_set(ready,lease,99)==1);
            return shared_get(ready,lease);
        }
        gate=mutex();
        changed=condition(gate);
        semaphore_flag=shared(gate,0);
        reports=channel(2,0);
        observer1=spawn(@observe,gate,changed,semaphore_flag,reports);
        observer2=spawn(@observe,gate,changed,semaphore_flag,reports);
        assert(receive(reports).obtained==1 && receive(reports).obtained==1);
        assert(with_lock(gate,@publish,changed,semaphore_flag,0)==0);
        assert(receive(reports).obtained==1 && receive(reports).obtained==1);
        assert(with_lock(gate,@publish,changed,semaphore_flag,17)==17);
        assert(await(observer1)==17 && await(observer2)==17);
        assert(observe(gate,changed,semaphore_flag,reports)==17);
        assert(with_lock(gate,@expired,changed,semaphore_flag)==99);
    )"));
}

void semaphoreOccupancy() {
    check(execute(R"(
        function integer occupy(event release,integer result,atomic active,atomic peak,channel<integer> arrived) {
            integer prior=atomic_fetch_add(active,1);
            if (prior+1>atomic_load(peak)) { atomic_compare_exchange(peak,prior,prior+1); }
            assert(send(arrived,result)=="success");
            assert(event_wait(release)=="success");
            assert(atomic_fetch_sub(active,1)>0);
            return result;
        }
        function integer launch(semaphore permits,event release,integer result,atomic active,atomic peak,channel<integer> arrived) {
            return with_permit(permits,@occupy,release,result,active,peak,arrived);
        }
        permit_pool=semaphore(1);
        gate=event();
        counter=atomic(0);
        high_water=atomic(0);
        arrived=channel(2,0);
        first=spawn(@launch,permit_pool,gate,1,counter,high_water,arrived);
        second=spawn(@launch,permit_pool,gate,2,counter,high_water,arrived);
        assert(receive(arrived).obtained==1);
        assert(atomic_load(counter)==1);
        assert(try_receive(arrived).state=="would_block");
        event_set(gate);
        assert(await(first)==1 && await(second)==2);
        assert(receive(arrived).obtained==1 && atomic_load(high_water)==1 && atomic_load(counter)==0);
    )"));
}

void teamPhasesAndEarlyExit() {
    check(execute(R"(
        function integer member(integer ordinal,team phases) {
            assert(barrier(phases)=="success");
            assert(barrier(phases)=="success");
            return ordinal;
        }
        function integer leaves_early(integer ordinal,team phases) {
            assert(barrier(phases)=="success");
            if (ordinal==1){return 1;}
            assert(barrier(phases)=="broken");
            return ordinal;
        }
        phases=team(70);
        outcomes=team_run(phases,@(integer ordinal)=>member(ordinal,phases),options(workers=1));
        assert(parcount(outcomes)==70 && parat(outcomes,65)==65 && parat(outcomes,70)==70);
        broken_phases=team(3);
        after_exit=team_run(broken_phases,@(integer ordinal)=>leaves_early(ordinal,broken_phases),options(workers=1));
        assert(parat(after_exit,3)==3);
    )"));
}

void typedPayloads() {
    check(execute(R"(
        algebra H=builtin_algebra("quaternion");
        function element<H> roundtrip(element<H> data){return data;}
        function pentarnion turn(pentarnion data){return data*j;}
        function complex conjugate_value(complex data){return conj(data);}
        function rational pass_fraction(rational data){return data;}
        element<H> basis_data=H.i+2*H.j;
        q=spawn(@roundtrip,basis_data);
        assert(await(q)==basis_data);
        pentarnion p=3+i;
        penta=spawn(@turn,p);
        assert(await(penta)==p*j);
        complex z=complex(1,2);
        conjugate=spawn(@conjugate_value,z);
        assert(await(conjugate)==complex(1,-2));
        exact_task=spawn(@pass_fraction,rational("17/31"));
        assert(await(exact_task)==rational("17/31"));
        tensor<rational,2> weights=tensor((rational("1/3"),rational("2/5")),[2],"rational");
        tuple formula=(complex(2,3),basis_data,rational("7/11"),bigint("123456789012345678901"),weights);
        channel packed=channel(1,options(evaluation=formula));
        assert(send(packed,options(evaluation=formula))=="success");
        record delivery=receive(packed);
        complex answer=complex(0,0);
        element<H> coordinates=H.i;
        rational scale_value=rational("0");
        bigint count_value=bigint("0");
        tensor<rational,2> tensor_value=weights;
        [answer,coordinates,scale_value,count_value,tensor_value]=delivery.value.evaluation;
        assert(answer==complex(2,3) && coordinates==basis_data && scale_value==rational("7/11"));
        assert(count_value==bigint("123456789012345678901") && tensor_value(2)==rational("2/5"));
    )"));
}

void orderedProducts() {
    check(execute(R"(
        function pentarnion bracketed(integer ordinal,pentarnion coefficient,pentarnion sample) {
            if (ordinal==1) { return coefficient*(sample*sample); }
            if (ordinal==2) { return (coefficient*sample)*sample; }
            if (ordinal==3) { return (sample*coefficient)*sample; }
            if (ordinal==4) { return sample*(coefficient*sample); }
            if (ordinal==5) { return (sample*sample)*coefficient; }
            return sample*(sample*coefficient);
        }
        pentarnion coefficient=i+2*j+3*k+ell;
        pentarnion sample=2+i+j+2*k-ell;
        assert(norm2(coefficient*(sample*sample)-(coefficient*sample)*sample)>1e-8);
        parallel_words=parmap(@(integer ordinal)=>bracketed(ordinal,coefficient,sample),1:6,options(workers=2));
        assert(norm2(parat(parallel_words,1)-coefficient*(sample*sample))<1e-11);
        assert(norm2(parat(parallel_words,2)-(coefficient*sample)*sample)<1e-11);
        assert(norm2(parat(parallel_words,3)-(sample*coefficient)*sample)<1e-11);
        assert(norm2(parat(parallel_words,4)-sample*(coefficient*sample))<1e-11);
        assert(norm2(parat(parallel_words,5)-(sample*sample)*coefficient)<1e-11);
        assert(norm2(parat(parallel_words,6)-sample*(sample*coefficient))<1e-11);
        function matrix multiply(integer order,matrix first,matrix second) {
            if(order==1){return first*second;}
            return second*first;
        }
        matrix aa=[1,2;0,3];
        matrix bb=[0,1;4,5];
        products=parmap(@(integer ordinal)=>multiply(ordinal,aa,bb),1:2,options(workers=2));
        assert(parat(products,1)==aa*bb && parat(products,2)==bb*aa);
        assert(parat(products,1)!=parat(products,2));
    )"));
}

void batchFailurePolicies() {
    check(execute(R"(
        function integer reject_two(integer n){
            if(n==2){error("task checkpoint diagnostic");}
            return n*n;
        }
        serial=parmap(@reject_two,9:8);
        assert(parcount(serial)==0);
        batch=parmap(@reject_two,0:4,options(error="collect",workers=2));
        assert(parcount(batch)==5 && parat(batch,1)==0 && parat(batch,5)==16);
        record item=parstatus(batch,3);
        assert(item.state=="failed" && item.error_code!="");
        integer first=parnext(batch,0);
        assert(first>=1 && first<=5);
    )"));
    requireFailure(execute(R"(
        function integer reject_two(integer n){
            if(n==2){error("task checkpoint diagnostic");}
            return n*n;
        }
        batch=parmap(@reject_two,1:4,options(error="stop",workers=2));
        assert(0,"the failing item must suppress this statement");
    )"),"R1923");
}

void checkpointReplay() {
    const auto temp=std::filesystem::temp_directory_path()/("penta-checkpoint-test-"+
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
    std::filesystem::create_directory(temp);
    struct Cleanup {
        std::filesystem::path folder;
        ~Cleanup(){
            std::error_code error;
            std::filesystem::remove(folder/"state.json",error);
            std::filesystem::remove(folder/"state.json.lock",error);
            std::filesystem::remove(folder,error);
        }
    } cleanup{temp};
    const std::string source=R"(
        function rational fraction(integer n){return rational(n)/rational(2*n+1);}
        items=parcheckpoint(@fraction,1:9,"state.json",options(workers=1,seed=7));
        assert(parat(items,9)==rational("9/19"));
    )";
    ExecutionOptions options;
    options.dataDirectory=temp;
    int calls=0;
    options.taskEvaluatorProbe=[&](auto,auto,const std::string& name){if(name=="fraction")++calls;};
    check(execute(source,{},options));
    require(calls==9,"The first run did not evaluate all checkpoint items.");
    check(execute(source,{},options));
    require(calls==9,"A restored item was evaluated again.");
    check(execute(source+"\n% unrelated comment\n",{},options));
    require(calls==9,"An unrelated trailing comment must not re-run the callback.");
    auto changed=source;
    changed.replace(changed.find("rational(2*n+1)"),15,"rational(3*n+1)");
    const auto mismatch=execute(changed,{},options);
    requireFailure(mismatch,"R2720");
    require(calls==9,"A changed callback must not reuse or overwrite its prior checkpoint.");
}
class ScratchProject {
public:
    explicit ScratchProject(std::string_view purpose) : path(std::filesystem::temp_directory_path() /
        ("penta-" + std::string(purpose) + "-" +
         std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()))) {
        require(std::filesystem::create_directory(path), "Could not create a temporary test project.");
    }
    ~ScratchProject() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
    const std::filesystem::path path;
};

void checkedCollectionAxesAndHelp() {
    const ScratchProject project("parallel-axes");
    ExecutionOptions options;
    options.dataDirectory = project.path;
    const std::string callbacks = R"(
        function integer accept_int(integer item) { return item>=2; }
        function integer accept_real(real item) { return item>=2; }
        function integer accept_row(matrix<1,2> item) { return item(1)>=2; }
        function integer wrong_row(matrix<2,1> item) { return item(1)>=2; }
        record vectors=options(axis="vector");
        record rows=options(axis="rows");
    )";
    for (const std::string command : {"parmap", "parfilter", "parcheckpoint"}) {
        int serial = 0;
        const auto call = [&](std::string arguments, std::string config) {
            if (command == "parcheckpoint") arguments += ",\"axis-" + std::to_string(++serial) + ".json\"";
            return command + "(" + arguments + config + ")";
        };
        const auto checkSelected = [&](const std::string& arguments, const std::string& config, bool rowMode) {
            const auto expression = call(arguments, config);
            if (command == "parfilter") {
                const std::string dimensions = rowMode ? "assert(size(results,1)==2 && size(results,2)==2);" :
                                                          "assert(numel(results)==2);";
                check(execute(callbacks + "matrix results=" + expression + ";" + dimensions, {}, options));
            } else check(execute(callbacks + "taskbatch<integer> results=" + expression +
                ";assert(parcount(results)==4 && parat(results,1)==0 && parat(results," +
                (rowMode ? "2" : "3") + ")==1);", {}, options));
        };
        for (const std::string config : {"", ",options(axis=\"vector\")", ",vectors"}) {
            checkSelected("@accept_int,0:3", config, false);
            checkSelected("@accept_real,[0;1;2;3]", config, false);
        }
        for (const std::string config : {",options(axis=\"rows\")", ",rows", ",with_options(rows,axis=\"rows\")"})
            checkSelected("@accept_row,[0,4;2,6;1,7;3,8]", config, true);

        const auto rejected = [&](const std::string& arguments, const std::string& config, std::string_view reason) {
            const auto result = execute(callbacks + call(arguments, config) + ";", {}, options);
            require(!result.analysis.ok() && std::any_of(result.analysis.diagnostics.begin(), result.analysis.diagnostics.end(),
                [&](const auto& item) { return item.code == "E2712" && item.message.find(reason) != std::string::npos; }),
                "Expected actionable analysis diagnostic for " + command);
        };
        rejected("@accept_int,1:4", ",options(axis=\"rows\")", "requires matrix");
        rejected("@wrong_row,[0,4;2,6;1,7;3,8]", ",options(axis=\"rows\")", "callback type and shape");
        rejected("@accept_int,1:4", ",options(axis=\"columns\")", "Choose axis");
        rejected("@accept_real,[1,2;3,4]", "", "dense matrix");
        requireFailure(execute(callbacks + call("@accept_int,1:4", ",rows") + ";", {}, options), "R2701");
        requireFailure(execute(callbacks + "record unknown_axis=with_options(vectors,axis=\"columns\");" +
            call("@accept_int,1:4", ",unknown_axis") + ";", {}, options), "R2701");
        requireFailure(execute(callbacks + "matrix data=[1,2;3,4];" + call("@accept_real,data", "") + ";",
                               {}, options), "R2701");
    }

    for (const auto& entry : penta::runtime::help::entries()) {
        if (entry.names.starts_with("tensor|")) break;
        if (entry.names.starts_with("parfor") || entry.names.starts_with("parmap|") ||
            entry.names.starts_with("parfilter|") || entry.names == "parcheckpoint")
            check(execute(entry.usage, {}, options));
    }
    require(std::filesystem::is_regular_file(project.path / "squares.json"), "The built-in checkpoint help example must commit.");
}

void exactBulkCollectionsAndAlgebraScans() {
    ExecutionOptions constrained;
    constrained.maxOdeSolves=2;
    requireFailure(execute("parlimits(options(solves=3));",{},constrained),"R2701");
    const ScratchProject project("typed-parallel");
    ExecutionOptions options;options.dataDirectory=project.path;
    check(execute(R"(
        function integer wide(integer n){
            if(n==1){return 0;}
            if(n==2){return 9007199254740991;}
            if(n==3){return 9007199254740992;}
            if(n==4){return 9007199254740993;}
            if(n==5){return -9007199254740991;}
            if(n==6){return -9007199254740992;}
            if(n==7){return -9007199254740993;}
            if(n==8){return 9223372036854775807;}
            return -9223372036854775807-1;
        }
        samples=parmap(@wide,1:9,options(workers=2,grain=2));
        tensor exact=parvalues_exact(samples);
        for(n=1:9){assert(exact(n)==bigint(wide(n)));assert(parat(samples,n)==wide(n));}
        assert(exact(4)==bigint("9007199254740993") && exact(8)==bigint("9223372036854775807"));
        assert(exact(9)==bigint("-9223372036854775808"));
        tensor empty=parvalues_exact(parmap(@wide,2:1));
        assert(tensorinfo(empty).elements==0 && tensorinfo(empty).entry_type=="bigint");
        tensor singleton=parvalues_exact(parmap(@wide,4:4));
        assert(singleton(1)==exact(4));
        tensor selected=parfilter_exact(@(integer x)=>x>9007199254740992,9007199254740991:9007199254740993);
        assert(selected(1)==exact(4));
        matrix legacy=parvalues(parmap(@wide,1:3));
        assert(legacy(1)==0 && legacy(3)==9007199254740992);
        save("wide-workspace.json","exact","empty");
        load("wide-workspace.json","exact","empty");
        assert(exact(4)==bigint("9007199254740993") && exact(9)==bigint("-9223372036854775808"));
        assert(tensorinfo(empty).elements==0);
        matrix aa=[1,1;0,1]; matrix bb=[1,0;1,1]; matrix initial=[2,1;0,2];
        assert(aa*bb!=bb*aa);
        operands=parmap(@(matrix row)=>reshape(row,2,2),[1,0,1,1;1,1,0,1;1,0,1,1],options(axis="rows"));
        callback product=@(matrix a,matrix b)=>a*b;
        prefixes=parscan_batch(product,operands,initial,options(associative=1,grain=1,workers=2));
        assert(parat(prefixes,1)==initial*aa && parat(prefixes,2)==(initial*aa)*bb);
        assert(parat(prefixes,3)==((initial*aa)*bb)*aa);
        exclusive=parscan_batch(product,operands,initial,options(mode="exclusive",associative=1,grain=2));
        assert(parat(exclusive,1)==initial && parat(exclusive,3)==(initial*aa)*bb);
        pentarnion u=i+j;
        pentarnion v=j+k;
        pentarnion w=2+i+ell;
        pentarnion init=2+j+ell;
        assert(norm2((u*v)*w-u*(v*w))>1e-8);
        words=parmap(@(pentarnion entry)=>entry,[u;v;w]);
        callback word_product=@(pentarnion a,pentarnion b)=>a*b;
        assert(norm2(parfold(word_product,words,init)-(((init*u)*v)*w))<1e-11);
        assert(norm2(parfold(word_product,words,init,options(mode="ordered_right"))-(u*(v*(w*init))))<1e-11);
        assert(norm2(parfold(word_product,words,init,options(mode="fixed_tree"))-((init*u)*(v*w)))<1e-11);
        assert(parfold(@(integer a,integer b)=>a+b,parmap(@(integer n)=>n,1:3),0,options(mode="fast",reorder=1))==6);
    )",{},options));
    requireFailure(execute(R"(
        wide=parmap(@(integer n)=>9007199254740992+n,1:1);
        matrix ignored=parvalues(wide);
    )"),"R2701");
    requireFailure(execute(R"(
        batch=parmap(@(integer n)=>n,1:3);
        display(parfold(@(integer a,integer b)=>a+b,batch,0,options(mode="fast")));
    )"),"R2701");
}

void streamingAndRefresh() {
    const ScratchProject project("parallel-stream");
    ExecutionOptions options;options.dataDirectory=project.path;
    auto program=[](std::size_t take,unsigned workers,std::string_view callback="n*n"){
        return "function integer work(integer n){return "+std::string(callback)+R"(;}
            pipe=parmap_async(@work,1:9,options(queue=1,grain=2,workers=)"+std::to_string(workers)+R"(,
                checkpoint="stream.json",checkpoint_every=2,seed=100));
            record details=parstreaminfo(pipe);
            assert(details.rows==9 && details.capacity==1);
            assert(details.restored==)"+std::to_string(take==4?0:4)+R"();
            integer previous=0;
            for(n=1:)"+std::to_string(take)+R"(){
                record item=parreceive(pipe,options(timeout=5));
                assert(item.state=="succeeded" && item.value==item.row*item.row && item.completion>previous);
                previous=item.completion;
            }
            parclose(pipe);
        )";
    };
    std::atomic_size_t calls=0;
    options.taskEvaluatorProbe=[&](auto,auto,std::string_view name){if(name=="work")++calls;};
    // New interpreter and worker count. Prefetched, uncommitted rows may be recomputed.
    check(execute(program(4,1),{},options));
    requireFailure(execute(R"(
        function integer reads_disk(integer n){
            record item=loadanalysis("outside.json",options(value=0));
            return n;
        }
        invalid_stream=parmap_async(@reads_disk,1:2,options(checkpoint="unsafe.json"));
    )",{},options),"R2720");
    require(!std::filesystem::exists(project.path/"unsafe.json"),"An unsafe checkpoint reserved a new manifest.");
    require(std::filesystem::exists(project.path/"stream.json.rows"/"2.json"),"Consumed rows did not persist in atomically numbered segments.");
    const auto first=calls.load();
    check(execute(program(5,2),{},options));
    require(calls.load()-first==5,"Resume reevaluated or republished a committed row.");
    const auto beforeChange=calls.load();
    requireFailure(execute(program(5,2,"n*n+1"),{},options),"R2720");
    require(calls==beforeChange,"Changed stream sources must be rejected before callback admission.");
    check(execute(R"(
        function integer detect(integer n){
            if(n==2){error("row-specific error");}
            return n;
        }
        pipe=parmap_async(@detect,1:4,options(workers=1,queue=1,error="collect"));
        integer count=0; integer rejected=0;
        for(n=1:4){
            record item=parreceive(pipe);
            if(item.state=="failed"){
                assert(item.row==2 && item.error_code=="R1923"); rejected=rejected+1;
            }else{assert(item.state=="succeeded" && item.value==item.row);count=count+1;}
        }
        record last=parreceive(pipe);
        assert(last.state=="exhausted" && count==3 && rejected==1);
        failfast=parmap_async(@detect,1:4,options(workers=1,queue=1));
        record first_success=parreceive(failfast);
        record terminal_failure=parreceive(failfast);
        assert(first_success.row==1 && first_success.state=="succeeded");
        assert(terminal_failure.row==2 && terminal_failure.state=="failed" && terminal_failure.error_code=="R1923");
        record stopped=parreceive(failfast);
        assert(stopped.state=="exhausted");
        abandoned=parmap_async(@detect,1:500,options(workers=1,queue=1,error="collect"));
        record first=parreceive(abandoned);
        parclose(abandoned);
        record closed=parreceive(abandoned);
        assert(closed.state=="exhausted");
        implicit_close=parmap_async(@(integer n)=>n,1:500,options(workers=1,queue=1));
    )",{},options));
}

void orderedStreaming() {
    const ScratchProject project("ordered-parallel-stream");
    ExecutionOptions options;options.dataDirectory=project.path;
    check(execute(R"(
        function integer ordered_work(integer n){
            if(n==2){error("ordered row error");}
            return n*n;
        }
        stopped=parmap_async(@ordered_work,1:8,options(ordered=1,queue=1,workers=4));
        record first=parreceive(stopped,options(timeout=5));
        record failure=parreceive(stopped,options(timeout=5));
        assert(first.row==1 && first.state=="succeeded" && first.value==1);
        assert(failure.row==2 && failure.state=="failed" && failure.error_code=="R1923");
        assert(parreceive(stopped).state=="exhausted");
        collected=parmap_async(@ordered_work,1:8,options(ordered=1,queue=1,workers=4,error="collect",schedule="static",grain=2));
        for(n=1:8){
            record item=parreceive(collected,options(timeout=5));
            assert(item.row==n);
            if(n==2){assert(item.state=="failed");}
            else{assert(item.state=="succeeded" && item.value==n*n);}
        }
        assert(parreceive(collected).state=="exhausted");
        assert(parstreaminfo(collected).queue_high_water==1);
        partial=parmap_async(@ordered_work,1:8,options(ordered=1,queue=2,workers=4,error="collect",
            checkpoint="ordered.json",checkpoint_every=2));
        for(n=1:4){
            record item=parreceive(partial,options(timeout=5));
            assert(item.row==n);
        }
        parclose(partial);
    )",{},options));
    check(execute(R"(
        function integer ordered_work(integer n){
            if(n==2){error("ordered row error");}
            return n*n;
        }
        resumed=parmap_async(@ordered_work,1:8,options(ordered=1,queue=1,workers=2,error="collect",
            checkpoint="ordered.json",checkpoint_every=2,schedule="guided"));
        assert(parstreaminfo(resumed).restored==3);
        record retry=parreceive(resumed,options(timeout=5));
        assert(retry.row==2 && retry.state=="failed");
        for(n=5:8){
            record item=parreceive(resumed,options(timeout=5));
            assert(item.row==n && item.state=="succeeded" && item.value==n*n);
        }
        assert(parreceive(resumed).state=="exhausted");
        abandoned=parmap_async(@ordered_work,3:500,options(ordered=1,queue=1,workers=8));
        assert(parreceive(abandoned,options(timeout=5)).row==1);
        parclose(abandoned);
        assert(parreceive(abandoned).state=="exhausted");
    )",{},options));
    requireFailure(execute(R"(
        invalid=parmap_async(@(integer n)=>n,1:2,options(ordered=2));
    )"),"R2701");
    if(tasks::Scheduler::instance().workerCount()<2)return;
    check(execute(R"(
        function integer gated_order(integer n,event release_first,event later_started){
            if(n==1){assert(event_wait(release_first,options(timeout=5))=="success");}
            if(n==3){event_set(later_started);}
            return n;
        }
        release_first=event();
        later_started=event();
        callback work=@(integer n)=>gated_order(n,release_first,later_started);
        pipe=parmap_async(work,1:5,options(ordered=1,queue=2,workers=2,grain=1));
        assert(event_wait(later_started,options(timeout=5))=="success");
        assert(parreceive(pipe,options(timeout=.05)).state=="timeout");
        record queued=parstreaminfo(pipe);
        assert(queued.queued==1 && queued.received==0);
        event_set(release_first);
        for(n=1:5){
            record item=parreceive(pipe,options(timeout=5));
            assert(item.state=="succeeded" && item.row==n && item.value==n);
        }
        assert(parreceive(pipe).state=="exhausted");
        assert(parstreaminfo(pipe).queue_high_water<=2);
    )",{},options));
}

void replenishedChunksAndDisjointTypedWrites() {
    if(tasks::Scheduler::instance().workerCount()>=2) {
        ExecutionOptions options;options.maxTasks=2;
        std::mutex mutex;
        std::condition_variable signal;
        std::size_t started=0;
        options.taskEvaluatorProbe=[&](auto,auto,std::string_view name){
            if(name!="staged")return;
            std::unique_lock lock(mutex);
            if(++started==1)
                require(signal.wait_for(lock,std::chrono::seconds(10),[&]{return started>=80;}),
                        "A running first chunk prevented another lane reaching row 80.");
            else if(started==80)signal.notify_all();
        };
        check(execute(R"(
            function integer staged(integer n){return n+3;}
            batch=parmap(@staged,1:101,options(workers=2,schedule="dynamic",grain=1,seed=33));
            assert(parcount(batch)==101 && parat(batch,1)==4 && parat(batch,101)==104);
        )",{},options));
    }
    check(execute(R"(
        threads(2);
        function integer row_settings(integer n){
            integer initial=threads();
            threads(1);
            return initial;
        }
        isolated=parmap(@row_settings,1:5,options(workers=1,grain=2));
        assert(parat(isolated,1)==2 && parat(isolated,5)==2);
        algebra H=builtin_algebra("quaternion");
        algebra S=builtin_algebra("split_quaternion");
        matrix<H,3,2> first=[H.i,H.j;H.i,H.j;H.i,H.j];
        matrix<S,3,2> second=[S.i,S.j;S.i,S.j;S.i,S.j];
        tensor<bigint,3> exact=tensor(bigint(0),[3]);
        parfor(n=1:3,options(workers=2,grain=2)){
            first(n,1)=n*H.i;
            second(n,2)=n*S.j;
            exact(n)=bigint("9007199254740993")+n;
        }
        assert(first(3,1)==3*H.i && second(2,2)==2*S.j);
        assert(exact(3)==bigint("9007199254740996"));
        copy=parmap(@(bigint x)=>x,exact,options(axis="vector"));
        tensor result=parvalues_exact(copy);
        assert(parat(copy,2)==exact(2) && result(1)==exact(1));
    )"));
}

void ordinaryOdeAndLogicalRowLimits() {
    const ScratchProject project("parallel-ode-solve-quota");
    ExecutionOptions execution;
    execution.dataDirectory = project.path;
    execution.odeCacheDirectory = project.path / ".penta-cache" / "ode";
    const std::string model = R"(
        ode workflow(t,pentarnion y;real rate){y'=-rate*y;}
        function pentarnion solve_row(integer row_id) {
            pentarnion initial=1+i-2*j;
            real rate=0.5+0.0005*row_id;
            solution trajectory=odesolve(workflow,y=initial,rate=rate,t0=0,t1=1,
                sample_step=.25,method="bdf",rtol=1e-10,atol=1e-12);
            return trajectory.y(end);
        }
    )";
    constexpr auto run = R"(
        taskbatch<pentarnion> rows=parmap(@solve_row,1:65,options(workers=1,grain=4,seed=523));
        assert(parcount(rows)==65);
        assert(norm2(parat(rows,65)-exp(-0.5325)*(1+i-2*j))<1e-15);
    )";
    std::atomic_int calls{0};
    execution.taskEvaluatorProbe = [&](auto, auto, const std::string& name) {
        if (name == "solve_row") ++calls;
    };
    const auto refused = execute(model + "parlimits(options(rows=65,solves=64,admissions=2));" + run,
                                 {}, execution);
    requireFailure(refused, "R1005");
    require(refused.runtimeDiagnostics.front().message.find("ODE solve") != std::string::npos && calls == 65,
        "The configured ODE limit must reject the 65th attempted solve.");
    calls = 0;
    check(execute(model + "parlimits(options(rows=65,solves=65,admissions=2));" + run, {}, execution));
    require(calls == 65, "Configuring a larger solve limit must allow all 65 ordinary ODE solves.");
    check(execute(R"(
        parlimits(options(rows=10000,admissions=2,operations=4000000));
        taskbatch<integer> work=parmap(@(integer row_id)=>row_id+1,1:10000,
            options(workers=2,schedule="guided",grain=7,seed=523));
        assert(parcount(work)==10000 && parat(work,1)==2 && parat(work,10000)==10001);
    )", {}, execution));
}

void checkpointPrecisionAndIntegrity() {
    const ScratchProject project("checkpoint-data");
    ExecutionOptions options;
    options.dataDirectory = project.path;
    std::atomic_int attempts{0};
    options.taskEvaluatorProbe = [&](auto, auto, const std::string& name) {
        if (name == "<anonymous>") ++attempts;
    };
    const auto path = project.path / "precision.json";
    const auto run = [&](std::string_view declaration) {
        InterpreterSession session;
        check(session.runCell(declaration, {}, options));
        return session.runCell(R"(
            callback compute=@(integer row_id)=>precise;
            points=parcheckpoint(compute,1:3,"precision.json",options(seed=912,workers=2));
            assert(parat(points,3)==mpreal("1/3",110,"up"));
        )", {}, options);
    };
    constexpr auto unchanged = "mpreal precise=mpreal(\"1/3\",110,\"up\");";
    check(run(unchanged));
    require(attempts == 3, "The precision checkpoint must run each row initially.");
    check(run(unchanged));
    require(attempts == 3, "A precision checkpoint must restore rounded values without rerunning their callbacks.");
    requireFailure(run("mpreal precise=mpreal(\"1/3\",90,\"down\");"), "R2720");
    require(attempts == 3, "A changed precision or rounding dependency must invalidate the prior checkpoint.");

    const auto verified = dataio::readBytes(path);
    {
        dataio::FileLease competing(project.path / "precision.json.lock");
        const auto locked = run(unchanged);
        requireFailure(locked, "R2720");
        require(locked.runtimeDiagnostics.front().message.find("lock") != std::string::npos,
            "The competing writer failure must identify the lease.");
    }
    require(dataio::readBytes(path) == verified, "A refused competing writer must leave the checkpoint untouched.");
    auto legacy = verified;
    constexpr std::string_view current = "\"version\":2";
    const auto version = legacy.find(current);
    require(version != std::string::npos, "The checkpoint must identify its manifest version.");
    legacy.replace(version, current.size(), "\"version\":1");
    dataio::writeBytesAtomic(path, legacy);
    const auto rejected = run(unchanged);
    requireFailure(rejected, "R2720");
    require(rejected.runtimeDiagnostics.front().message.find("new .json path") != std::string::npos &&
        dataio::readBytes(path) == legacy, "Legacy checkpoints need a nondestructive rerun diagnostic.");

    const auto incomplete = verified.substr(0, verified.size() / 2);
    dataio::writeBytesAtomic(path, incomplete);
    requireFailure(run(unchanged), "R2720");
    require(dataio::readBytes(path) == incomplete && attempts == 3, "Malformed input must not be overwritten or replayed.");
}


void checkpointWorksheetDependencies() {
    const ScratchProject project("checkpoint-worksheet-dependencies");
    ExecutionOptions execution;
    execution.dataDirectory = project.path;
    execution.odeCacheDirectory = project.path / ".penta-cache" / "ode";
    penta::language::AnalysisOptions upstream;
    upstream.sourceIdentity = "model worksheet cell";
    upstream.sourceDirectory = project.path;
    auto helper = upstream;
    helper.sourceIdentity = "helper worksheet cell";
    auto downstream = upstream;
    downstream.sourceIdentity = "checkpoint worksheet cell";
    std::atomic_int invocations{0};
    execution.taskEvaluatorProbe = [&](auto, auto, const std::string& name) {
        if (name == "endpoint" || name == "<anonymous>") ++invocations;
    };
    const auto run = [&](std::string_view model, std::string_view function, std::string source,
                         std::string_view checkEndpoint, double gamma = 1.0) {
        auto actualUpstream = upstream;
        actualUpstream.gamma = gamma;
        InterpreterSession reopened;
        check(reopened.runCell(model, actualUpstream, execution));
        if (!function.empty()) check(reopened.runCell(function, helper, execution));
        auto result = reopened.runCell(source, downstream, execution);
        if (result.ok() && !checkEndpoint.empty()) check(reopened.runCell(checkEndpoint, downstream, execution));
        return result;
    };
    const std::string direct = R"(
        callback observation=@(integer initial)=>deval(odesolve(decay,y=initial,t0=0,t1=1,
            sample_step=.25,rtol=1e-10,atol=1e-12),1);
        result=parcheckpoint(observation,1:1,"direct.json",options(workers=1,grain=1,seed=42));
    )";
    const std::string withHelper = R"(
        function real endpoint(integer initial) {
            solution trajectory=odesolve(decay,y=initial,t0=0,t1=1,sample_step=.25,rtol=1e-10,atol=1e-12);
            return deval(trajectory,1);
        }
        function real delegate(integer initial) { return endpoint(initial); }
    )";
    constexpr auto named = R"(
        callback observation=@(integer initial)=>delegate(initial);
        result=parcheckpoint(observation,1:1,"helper.json",options(workers=1,seed=42));
    )";
    const std::string one = "ode decay(t,real y){y'=-y;}";
    const std::string two = "ode decay(t,real y){y'=-2*y;}";
    constexpr auto checkOne = "assert(abs(parat(result,1)-exp(-1))<3e-9);";
    constexpr auto checkTwo = "assert(abs(parat(result,1)-exp(-2))<3e-9);";

    check(run(one, {}, direct, checkOne));
    require(invocations == 1, "The worksheet baseline must run the ordinary solver callback once.");
    auto workers = direct;
    workers.replace(workers.find("workers=1,grain=1"), 17, "workers=2,grain=2");
    check(run(one, {}, workers, checkOne));
    require(invocations == 1, "Worker/grain changes must reuse the recorded endpoint in a new session.");
    const auto staleModel = run(two, {}, direct, {});
    requireFailure(staleModel, "R2720");
    require(staleModel.runtimeDiagnostics.front().message.find("ODE model 'decay'") != std::string::npos,
        "The checkpoint diagnostic must identify the changed ODE model.");
    require(invocations == 1, "Rejecting a stale checkpoint must happen before any solver callback.");
    auto fresh = direct;
    fresh.replace(fresh.find("direct.json"), 11, "fresh.json");
    check(run(two, {}, fresh, checkTwo));
    require(invocations == 2, "An intentional fresh run must execute the modified solver callback.");
    const auto staleContext = run(one, {}, direct, {}, 0.75);
    requireFailure(staleContext, "R2720");
    require(staleContext.runtimeDiagnostics.front().message.find("gamma") != std::string::npos,
        "The checkpoint diagnostic must identify the changed algebra parameter.");

    check(run(one, withHelper, named, checkOne));
    const auto helperReuseCalls = invocations.load();
    check(run(one, withHelper, named, checkOne));
    require(invocations == helperReuseCalls, "A transitive helper must not prevent a valid unchanged resume.");
    const auto staleTransitive = run(two, withHelper, named, {});
    requireFailure(staleTransitive, "R2720");
    require(staleTransitive.runtimeDiagnostics.front().message.find("ODE model 'decay'") != std::string::npos,
        "An upstream model change must also invalidate a transitive helper.");
    auto changedHelper = withHelper;
    changedHelper.replace(changedHelper.find("return deval"), 12, "return 2*deval");
    const auto staleHelper = run(one, changedHelper, named, {});
    requireFailure(staleHelper, "R2720");
    require(staleHelper.runtimeDiagnostics.front().message.find("endpoint") != std::string::npos,
        "The checkpoint diagnostic must name a changed transitive helper.");
    require(invocations == helperReuseCalls, "Rejecting a changed helper must not execute it.");
    check(run(one, {}, direct, checkOne));
}

void backgroundOwnership() {
    auto jobs=std::make_shared<BackgroundJobs>();
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=jobs;
    options.backgroundOrigin={"test-session","worksheet","cell-one","revision-one"};
    check(session.runCell(R"(
        function integer finish_later(event signal){
            assert(event_wait(signal)=="success");
            return 73;
        }
        latch=event();
        active_job=background(@finish_later,latch);
    )",{},options));
    const auto initial=jobs->snapshots();
    require(initial.size()==1&&initial[0].origin.revision=="revision-one","Missing background provenance.");
    auto forward=options;
    forward.backgroundOrigin.cell="cell-two";
    check(session.runCell("integer unrelated=42;assert(unrelated==42);",{},forward));
    const auto failed=session.runCell(R"(
        blocked=event();
        rejected_job=background(@finish_later,blocked);
        error("roll back this worksheet cell");
    )",{},forward);
    require(failed.status==ExecutionStatus::RuntimeError&&jobs->snapshots().size()==1,
            "Failed worksheet leaked a job into the registry.");
    check(session.runCell("event_set(latch);assert(await(active_job)==73);",{},forward));
    const auto result=jobs->snapshots();
    require(result.size()==1&&result[0].state=="succeeded"&&result[0].result=="73",
            "Background result did not remain attached to the source revision.");
}
}

int main() {
    try {
        concurrentEvaluators();
        languageContracts();
        backgroundOwnership();
        checkpointReplay();
        checkedCollectionAxesAndHelp();
        checkpointWorksheetDependencies();
        checkpointPrecisionAndIntegrity();
    ordinaryOdeAndLogicalRowLimits();
    exactBulkCollectionsAndAlgebraScans();
    replenishedChunksAndDisjointTypedWrites();
    streamingAndRefresh();
    orderedStreaming();
        nestedCollections();
        immutableCapture();
        futureOrderingAndConsumers();
        twoProducerChannel();
        conditionPredicates();
        semaphoreOccupancy();
        teamPhasesAndEarlyExit();
        typedPayloads();
        orderedProducts();
        batchFailurePolicies();
        aggregateLimits();
        aggregateNativeWork();
        guardAndPermitReuse();
        backgroundCancellationAndFrames();
        cancellationLifecycle();
        interruptedCheckpointReplay();
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
