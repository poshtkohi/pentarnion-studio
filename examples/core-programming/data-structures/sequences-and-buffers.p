% Work queues, fixed arrays and compact samples
% Ordered structures keep the type of their initial prototype.

record knots = sequence("array", 0.0, 3);
knots = seq_set(knots, 2, 0.5);
knots = seq_set(knots, 3, 1.0);
assert(seq_size(knots) == 3);
assert(seq_get(knots, 2) == 0.5);

record milestones = sequence("list", "");
milestones = seq_push(milestones, "discretize");
milestones = seq_push_front(milestones, "initialize");
assert(seq_get(milestones, 1) == "initialize");

record pending = sequence("queue", "");
pending = seq_push(pending, "coarse-grid");
pending = seq_push(pending, "fine-grid");
record after_first = seq_pop(pending);
assert(seq_peek(pending) == "coarse-grid");
assert(seq_peek(after_first) == "fine-grid");
display("Next mesh job:", seq_peek(after_first));

% A stack is last-in first-out. A deque can receive work on either end.
record undo_history = sequence("stack", "");
undo_history = seq_push(undo_history, "initial-domain");
undo_history = seq_push(undo_history, "extended-domain");
assert(seq_peek(undo_history) == "extended-domain");
undo_history = seq_pop(undo_history);
assert(seq_peek(undo_history) == "initial-domain");

record sweep = sequence("deque", "");
sweep = seq_push(sweep, "tail");
sweep = seq_push_front(sweep, "head");
sweep = seq_pop_back(sweep);
assert(seq_size(sweep) == 1 && seq_peek(sweep) == "head");

% Lower numeric priority comes first. Equal priorities keep insertion order.
record priority_jobs = sequence("priority_queue", "");
priority_jobs = seq_push(priority_jobs, "archive", 5);
priority_jobs = seq_push(priority_jobs, "validate", 1);
priority_jobs = seq_push(priority_jobs, "compare", 1);
assert(seq_peek(priority_jobs) == "validate");
priority_jobs = seq_pop(priority_jobs);
assert(seq_peek(priority_jobs) == "compare");

% A full ring keeps the most recent three sensor samples.
record recent = sequence("ring", 0.0, 3);
recent = seq_push(recent, 0.5);
recent = seq_push(recent, 0.75);
recent = seq_push(recent, 1.0);
recent = seq_push(recent, 1.25);
assert(seq_size(recent) == 3 && seq_get(recent, 1) == 0.75);
assert(seq_get(recent, 3) == 1.25);
display("Oldest retained sample:", seq_peek(recent));

record header = bytes_from_hex("0a14FF");
header = seq_set(header, 2, 32);
assert(seq_get(header, 3) == 255 && bytes_hex(header) == "0a20ff");

boolean marked = true;
record observed = bitset_new(65);
observed = bitset_set(observed, 1, marked);
observed = bitset_set(observed, 33, marked);
record masks = bitset_new(65);
masks = bitset_set(masks, 33, marked);
masks = bitset_set(masks, 65, marked);
record common = bitset_combine(observed, masks, "intersection");
assert(bitset_count(common) == 1 && bitset_get(common, 33));
assert(bitset_count(bitset_combine(observed, masks, "xor")) == 2);
display("Sequence and buffer checks passed.");
