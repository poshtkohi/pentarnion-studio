% Run this example in its project to put outputs under results/.
path output = fs.project_root().join("results", "file-and-folder-example");
fs.create_directory(output);

path summary = output.join("summary.txt");
fs.write_text(summary, "Wave run complete.", true);
fs.append_text(summary, " Diagnostics saved.");
assert(fs.read_text(summary) == "Wave run complete. Diagnostics saved.");

path temporary = output.join("temporary.txt");
path copy = output.join("summary-copy.txt");
fs.copy(summary, temporary, false, true);
fs.move(temporary, copy, true);
assert(fs.is_file(copy));
assert(fs.is_directory(output));
assert(!fs.exists(temporary));

path payload = output.join("samples.bin");
fs.write_bytes(payload, bytes_from_hex("001020"), true);
fs.append_bytes(payload, bytes_from_hex("3040"));
assert(bytes_hex(fs.read_bytes(payload, 2, 3)) == "203040");

record info = fs.stat(payload);
assert(info.size == 5);
assert(seq_size(fs.list(output)) >= 3);
fs.remove(copy);
display("Saved results in", output.text());
