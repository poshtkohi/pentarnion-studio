% Run after ordered-chart-study.p or ordered-chart-study.pw from the same folder.
record archive = archiveinfo("ordered-chart-study.archive.json");
assert(archive.history_complete==1);
record replayed = replayexperiment("ordered-chart-study.archive.json",
    options(output_directory="ordered-chart-replay"));
assert(replayed.ok==1);
display("Replayed variables",replayed.variables);
