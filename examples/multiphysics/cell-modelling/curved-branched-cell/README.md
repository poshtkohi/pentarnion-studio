# Diffusion and loss in a curved branched cell

A sealed branched body has tapered processes and a concentration gradient. The tracer diffuses and undergoes first-order loss. This scaled geometry illustrates the numerical method, with no measured biological parameters.

Open [project.pprj](project.pprj), select [curved-branched-cell.p](curved-branched-cell.p) and choose **Run File**.

## Inspect the anatomy and the mesh

Rotate each cone onto a segment axis and overlap its parent before taking the Boolean union. A small sphere rounds the fork where the trunk meets the daughter processes, helping the quadratic cells follow the junction without folding. The curved mesh follows the soma, tapering walls and two daughter processes. Compare the integrated volume with the CAD solid and inspect mesh quality near the junctions.

## Test the inventory

The reaction is $-0.6u$. Diffusion redistributes material within the sealed body. Integrating leaves $M'=-0.6M$. Backward Euler gives $M_n=M_0(1+0.6\Delta t)^{-n}$. The script checks this discrete prediction at every saved time.

The plot follows concentrations inside the west process, the soma and the upper daughter process. Their different rates of change reflect both transport and loss. Set the source to zero and adjust the inventory reference to reproduce a conservation experiment.

Compare · [Diffusion alone on a faceted mesh](../adaptive-branched-cell/README.md)
