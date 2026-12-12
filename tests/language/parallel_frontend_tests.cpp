#include "language/frontend.hpp"
#ifdef PENTA_STAGED_PARALLEL_HELP
#include "../parallel-help-stage/help_catalog.hpp"
#else
#include "runtime/help_catalog.hpp"
#endif

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string_view>

using namespace penta::language;

void require(bool condition, std::string_view message) {
    if (!condition) throw std::runtime_error(std::string(message));
}

void accepted(std::string_view source, AnalysisOptions options = {}) {
    const auto result = analyse(source, options);
    for (const auto& diagnostic : result.diagnostics)
        if (diagnostic.severity == Severity::Error) std::cerr << diagnostic.code << ' ' << diagnostic.message << '\n';
    require(result.ok(), source);
}

void rejected(std::string_view source, std::string_view message) {
    const auto result = analyse(source);
    require(!result.ok() && std::any_of(result.diagnostics.begin(), result.diagnostics.end(), [message](const auto& item) {
        return item.severity == Severity::Error && item.message.find(message) != std::string::npos;
    }), source);
}

int main() {
    const auto source = R"(
function integer square_value(integer input_value) { return input_value*input_value; }
matrix values = zeros(3,1);
parfor (idx=3:-1:1, options(workers=2,schedule="guided",grain=1)) {
    integer offset = idx+1;
    values(idx) = square_value(offset);
}
taskgroup {
    job=spawn(@square_value,4);
    integer observed=await(job);
    future<integer> continued=task_then(job,@square_value);
    [integer first,integer second]=await_all(job,continued);
    integer ordinal=await_any(continued,job);
}
batch=parmap(@square_value,0:3,options(error="collect"));
integer item=parat(batch,2);
matrix collected=parvalues(batch);
record status=parstatus(batch,1);
integer next_index=parnext(batch,status.completion);
integer folded=parfold(@(integer lhs,integer rhs)=>lhs+rhs,batch,0,options(mode="ordered"));
matrix kept=parfilter(@(integer item_value)=>item_value>1,1:4);
matrix prefixes=parscan(@(integer lhs,integer rhs)=>lhs+rhs,batch,0);
taskbatch<integer> resumable=parcheckpoint(@square_value,1:4,"square.json",options(workers=2));
job<integer> longer_run=background(@square_value,6);
integer recovered=await(longer_run);
)";
    accepted(source);
    const auto result = analyse(source);
    const auto& statements = result.program.statements;
    require(statements[2].kind == StatementKind::ParallelFor && statements[2].name == "idx" &&
        statements[2].names == std::vector<std::string>{"values"} && statements[2].arguments.size() == 1,
        "ParallelFor must carry a checked iterator, options and disjoint outputs");
    require(statements[3].kind == StatementKind::TaskGroup, "TaskGroup must have a real AST node");
    accepted(R"(
function [integer,real] pair_values(integer input_value) { return input_value, 0.5; }
function void no_result() { return; }
future<tuple> pair_job=spawn(@pair_values,7);
[integer first,real second]=await(pair_job);
future<void> void_job=spawn(@no_result);
await(void_job);
function integer accept_future(future<integer> pending) { return await(pending); }
function integer identity_value(integer input_value) { return input_value; }
integer finished=accept_future(spawn(@identity_value,9));
function real row_sum(matrix row_item) { return row_item(1)+row_item(2); }
taskbatch<real> rows=parmap(@row_sum,[1,2;3,4],options(axis="rows"));
)");
    accepted(R"(
function integer add_shared(guard lease, shared<integer> box) {
    shared_set(box,lease,shared_get(box,lease)+1);
    return shared_get(box,lease);
}
mutex gate=mutex();
shared<integer> box=shared(gate,0);
condition changed=condition(gate);
channel<real> stream=channel(2,0.0,options(bytes=4096));
condition_notify(changed,1);
integer total=with_lock(gate,@add_shared,box);
string outcome=send(stream,2.0,options(timeout=1));
record received=try_receive(stream);
real value=received.value;
atomic flags=atomic(0);
integer past=atomic_fetch_add(flags,1);
record change=atomic_compare_exchange(flags,1,0);
)");
    AnalysisOptions legacy;
    legacy.languageVersion = "0.1";
    accepted("integer spawn=7; integer parfor=2; integer mutex=3;", legacy);
    accepted("function integer event(integer coordinate) { return coordinate; } integer current=event(2); record shared=options(x=1); record guard=shared;");
    rejected("integer total=0; parfor(idx=1:3) { total=total+idx; }", "cannot write captured variable 'total'");
    rejected("matrix values=zeros(3,1); parfor(idx=1:3) { values(1)=idx; }", "cannot write captured variable");
    rejected("matrix values=zeros(3,1); parfor(idx=1:3) { values(idx)=values(idx)+1; }", "cannot be read inside its loop");
    rejected("parfor(idx=1:3) { idx=1; }", "cannot write captured variable 'idx'");
    rejected("parfor(idx=1:3) { break; }", "break is ambiguous");
    rejected("parfor(idx=1:3) { taskgroup {} }", "Place taskgroup outside parfor");
    rejected("function integer key_value() { return 2; } future<real> job=spawn(@key_value);", "specified task handle and payload type");
    rejected("channel<real> stream=channel(2,0.0); try_send(stream,2);", "matching message");
    rejected("function void scoped(guard lease){ callback leak=@()=>lease; }", "cannot be captured");
    rejected("function void scoped(guard lease){ taskgroup {} }", "Release the mutex guard");
    rejected("matrix data=zeros(3,1); parfor(idx=1:3) { parfor(inner=1:2) { real item=data(inner); } data(idx)=idx; }", "cannot be read inside its loop");
    for (const auto& entry : penta::runtime::help::entries()) {
        if (entry.names.starts_with("par") || entry.names.starts_with("taskgroup") || entry.names.starts_with("await_all") ||
            entry.names.starts_with("background") || entry.names.starts_with("mutex") || entry.names.starts_with("condition") ||
            entry.names.starts_with("channel") || entry.names.starts_with("atomic") || entry.names.starts_with("event|") ||
            entry.names.starts_with("team")) {
            if (entry.names != "parallel_info") accepted(entry.usage);
        }
        if (entry.names.starts_with("tensor|")) break; // Previous reference catalogue begins here.
    }
    std::cout << "Parallel frontend probes passed\n";
}
