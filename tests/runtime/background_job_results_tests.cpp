#include "runtime/interpreter.hpp"

#include <chrono>
#include <iostream>
#include <stdexcept>
#include <thread>

namespace {
using penta::runtime::BackgroundJobSnapshot;
using namespace penta::runtime;

void require(bool ok,const char* reason) {
    if(!ok)throw std::runtime_error(reason);
}
void checked(const ExecutionResult& result) {
    if(result.ok())return;
    for(const auto& message:result.analysis.diagnostics)std::cerr<<message.code<<" "<<message.message<<'\n';
    for(const auto& message:result.runtimeDiagnostics)std::cerr<<message.code<<" "<<message.message<<'\n';
    throw std::runtime_error("Unit did not execute successfully.");
}
template<class Predicate>
BackgroundJobSnapshot awaitSnapshot(const BackgroundJobs& registry,Predicate ready) {
    const auto end=std::chrono::steady_clock::now()+std::chrono::seconds(5);
    do {
        const auto rows=registry.snapshots();
        if(rows.size()==1&&ready(rows.front()))return rows.front();
        if(rows.size()==1&&rows.front().state=="failed")
            throw std::runtime_error("The background test job failed: "+rows.front().error);
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    } while(std::chrono::steady_clock::now()<end);
    throw std::runtime_error("Timed out waiting for the job to reach its test gate.");
}

void typedResultAndTelemetry() {
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=std::make_shared<BackgroundJobs>();
    options.backgroundOrigin={"session","worksheet","launch","rev1"};
    checked(session.runCell(R"(
        function integer controlled_step(event release,integer n) {
            assert(event_wait(release)=="success");
            return n*n;
        }
        function record calculate(event release,matrix samples) {
            callback stationary=@(integer n)=>controlled_step(release,n);
            taskbatch<integer> results=parmap(stationary,1:4,options(workers=1,seed=42));
            return options(exact=rational("5/17"), fine=mpreal("1.000000000000000000000000001",80),
                           last=parat(results,4), sample_count=size(samples,2));
        }
        latch=event();
        matrix observations=zeros(1,2048);
        active_job=background(@calculate,latch,observations);
    )",{},options));
    const auto gate=awaitSnapshot(*options.backgroundJobs,[](const auto& row){
        return row.telemetry.workItemsTotal==4&&row.telemetry.tasksWaiting>=2;
    });
    require(gate.telemetry.workItemsSucceeded==0,"Work counted before its callback could return.");
    require(gate.telemetry.operations>0,"No interpreted operations reported.");
    require(gate.telemetry.retainedBytes>=2048*sizeof(double),"The captured matrix is absent from job memory.");
    require(gate.telemetry.peakRetainedBytes>=gate.telemetry.retainedBytes,"Peak memory is below current memory.");
    require(!gate.typedResult,"A pending job published a typed result.");

    checked(session.runCell("integer isolated=0;for(n=1:30){isolated=isolated+n;}",{},options));
    const auto isolated=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.telemetry.tasksWaiting>=2;});
    require(isolated.telemetry.operations==gate.telemetry.operations,"Unrelated foreground work changed job metrics.");

    checked(session.runCell(R"(
        event_set(latch);
        record answer=await(active_job);
        record measures=taskinfo(active_job);
        assert(answer.last==16 && measures.metrics_available==1);
        assert(measures.work_items_succeeded==4 && measures.peak_retained_bytes>0);
    )",{},options));
    const auto complete=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(complete.origin.revision=="rev1","The job lost its originating revision.");
    require(complete.telemetry.tasksSubmitted==2&&complete.telemetry.tasksSucceeded==2,
        "A four-row map should admit one worker lane plus the job owner.");
    require(complete.telemetry.taskWaitSeconds>0,"The background owner did not report its child-scope wait.");
    require(complete.telemetry.workItemsTotal==4&&complete.telemetry.workItemsSucceeded==4,
        "The job did not complete all planned work.");
    require(complete.telemetry.peakRetainedBytes>=gate.telemetry.peakRetainedBytes,
        "Peak retained data decreased.");
    require(complete.typedResult&&complete.typedResult->size()<=maxArchivedJobResultBytes,
        "The successful job did not publish its bounded typed data.");

    checked(session.submit("clear active_job;",{},options));
    const auto archiveOnly=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(archiveOnly.typedResult==complete.typedResult&&archiveOnly.result==complete.result,
        "Clearing a completed job handle lost its saved result or summary.");
    require(archiveOnly.telemetry.retainedBytes==archiveOnly.typedResult->size(),
        "History retained the live job payload in addition to the bounded archive.");

    InterpreterSession reopened;
    checked(reopened.restoreArchivedJobResult(*complete.typedResult,"recovered"));
    checked(reopened.runCell(R"(
        assert(recovered.exact==rational("5/17"));
        assert(recovered.fine>mpreal("1",80));
        assert(recovered.fine==mpreal("1.000000000000000000000000001",80));
        assert(recovered.last==16 && recovered.sample_count==2048);
    )"));
    require(!reopened.restoreArchivedJobResult(*complete.typedResult,"recovered").ok(),
        "Restore silently replaced a worksheet binding.");

    penta::language::AnalysisOptions incompatible;
    incompatible.gamma=0.25;
    InterpreterSession incompatibleSheet;
    require(!incompatibleSheet.restoreArchivedJobResult(*complete.typedResult,"unwanted",incompatible).ok(),
        "Restore accepted an incompatible algebra context.");
    InterpreterSession malformed;
    require(!malformed.restoreArchivedJobResult(R"({"format":"PentarnionWorkspace","version":1,"algebra":"A_gamma_v1","gamma":1,"variables":{"job_result":{"type":"function","value":{}}}})","unwanted").ok(),
        "Restore accepted callable data.");
    require(!malformed.restoreArchivedJobResult(std::string(maxArchivedJobResultBytes+1,'x'),"unwanted").ok(),
        "Restore accepted an oversized typed archive.");
    ExecutionOptions stopped;
    stopped.cancellation=std::make_shared<std::atomic_bool>(true);
    require(malformed.restoreArchivedJobResult(*complete.typedResult,"unwanted",{},stopped).status==ExecutionStatus::Cancelled,
        "Restore ignored cancellation.");
    require(!malformed.runCell("display(unwanted);").ok(),"Failed restore changed the workspace.");
}

void restoreStructuresFromParallelJob() {
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=std::make_shared<BackgroundJobs>();
    options.backgroundOrigin={"session","worksheet","structures","rev1"};
    checked(session.runCell(R"(
        function integer read_identifier(record observations,integer row_index) {
            record found=table_get(observations,"identifier",row_index);
            assert(!found.missing);
            return found.integer_value;
        }
        function record collect_observations() {
            record identifiers=table_column("integer",(9007199254740993,22,33));
            record measurements=table_column("real",[2.5;3.25;4.75],[0;1;0]);
            record observations=table_create(options(identifier=identifiers,measurement=measurements));
            callback lookup=@(integer index)=>read_identifier(observations,index);
            taskbatch<integer> results=parmap(lookup,1:3,options(workers=1,seed=42));
            record pending=sequence("queue",0);
            pending=seq_push(pending,parat(results,1));
            pending=seq_push(pending,parat(results,3));
            return options(observations=observations,pending=pending);
        }
        active_structures=background(@collect_observations);
    )",{},options));
    const auto completed=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(completed.telemetry.workItemsSucceeded==3,"The job did not complete the table lookups in parmap.");
    require(completed.typedResult&&!completed.typedResult->empty(),"The job did not archive the table and queue.");

    InterpreterSession reopened;
    checked(reopened.restoreArchivedJobResult(*completed.typedResult,"recovered"));
    checked(reopened.runCell(R"(
        record first_id=table_get(recovered.observations,"identifier",1);
        record absent=table_get(recovered.observations,"measurement",2);
        record present=table_get(recovered.observations,"measurement",3);
        integer exact_identifier=first_id.integer_value;
        integer first_queued=seq_get(recovered.pending,1);
        integer second_queued=seq_get(recovered.pending,2);
        assert(exact_identifier==9007199254740993 && !first_id.missing);
        assert(absent.missing && !present.missing && present.real_value==4.75);
        assert(seq_size(recovered.pending)==2 && first_queued==exact_identifier && second_queued==33);
    )"));
}

void largeCompletedResultsFollowTheLanguageHandle() {
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=std::make_shared<BackgroundJobs>();
    checked(session.runCell(R"(
        function matrix allocate_result() {
            return zeros(512,512);
        }
        large_job=background(@allocate_result);
        large_alias=large_job;
    )",{},options));
    const auto finished=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(finished.telemetry.retainedBytes>=262144*sizeof(double),
        "The live handle did not retain its matrix.");
    require(!finished.typedResult,"The oversized matrix unexpectedly has a history archive.");

    checked(session.submit("clear large_job;assert(size(await(large_alias),2)==512);",{},options));
    const auto aliased=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(aliased.telemetry.retainedBytes==finished.telemetry.retainedBytes,
        "Clearing one handle freed the matrix while a live alias remained.");
    checked(session.submit("clear large_alias;",{},options));
    const auto cleared=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(cleared.id==finished.id&&cleared.result==finished.result,
        "Clearing the matrix handle removed useful job history.");
    if(cleared.telemetry.retainedBytes!=0)
        throw std::runtime_error("Job history pinned "+std::to_string(cleared.telemetry.retainedBytes)+
            " bytes after the last handle was cleared.");
}

void idleSessionReleasesUnboundJobResults() {
    InterpreterSession session;
    ExecutionOptions options;
    options.backgroundJobs=std::make_shared<BackgroundJobs>();
    checked(session.runCell(R"(
        function matrix payload() {
            return zeros(512,512);
        }
        function void launch_without_binding() {
            temporary=background(@payload);
        }
        launch_without_binding();
    )",{},options));
    // No later interpreter command is allowed to drain the owner here.
    const auto job=awaitSnapshot(*options.backgroundJobs,[](const auto& row){return row.state=="succeeded";});
    require(job.telemetry.peakRetainedBytes>=512*512*sizeof(double),"The unbound job did not produce its matrix.");
    if(job.telemetry.retainedBytes!=0)
        throw std::runtime_error("An idle session pinned "+std::to_string(job.telemetry.retainedBytes)+
            " bytes from an unbound completed job.");
}
}

int main() {
    try {
        idleSessionReleasesUnboundJobResults();
        largeCompletedResultsFollowTheLanguageHandle();
        typedResultAndTelemetry();
        restoreStructuresFromParallelJob();
    }
    catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
