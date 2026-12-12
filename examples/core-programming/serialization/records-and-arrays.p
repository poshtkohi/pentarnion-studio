% Preserve the integer exactly, along with the matrix shape and algebra value.
record run_data = options(
    id=9007199254740993,
    label="Clifford–Pentarnion benchmark",
    samples=[1.0, 2.0; 3.0, 4.0],
    initial=1.0 + i - 2.0*j);

string encoded = serialize.to_json(run_data, true);
record decoded = serialize.from_json(encoded, run_data);
assert(decoded.id == 9007199254740993);
assert(decoded.samples(2,1) == 3.0);
assert(decoded.initial == run_data.initial);

record bytes = serialize.to_binary(run_data);
record unpacked = serialize.from_binary(bytes, run_data);
assert(unpacked.label == run_data.label);
assert(unpacked.samples(1,2) == 2.0);
display("Run ID", unpacked.id);
display("Bytes in binary snapshot", seq_size(bytes));
