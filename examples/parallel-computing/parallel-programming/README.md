# Parallel programming and background jobs

Schedule independent array work, collect background results, and save computations that can be resumed or reopened.

## Run in Studio

Open [project.pprj](project.pprj). Use **Run File** for a script or **Run All** for its worksheet partner.

| Example | Script | Worksheet | What it demonstrates |
| --- | --- | --- | --- |
| Disjoint tiles | [Script](disjoint-tiles.p) | [Worksheet](disjoint-tiles.pw) | Scheduling, indexed results, reductions, scans, and disjoint strided rows. |
| Background ownership | [Script](background-owner.p) | [Worksheet](background-owner.pw) | Explicitly adopting work completed in a background job. |
| Checkpoint | [Script](checkpoint.p) | [Worksheet](checkpoint.pw) | Writing a rational computation to `rational-batch.json` in the working directory. Keep the source and inputs the same when repeating this example. |
| Typed result | [Script](typed-job-result.p) | [Worksheet](typed-job-result.pw) | Returning an exact fraction and a multiprecision number. For the worksheet, wait for the job to finish, save, and reopen it to inspect the restored result. |

[Parallel Computing examples](../README.md)
