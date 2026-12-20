# Opening and closing a gate under voltage clamp

Switch a terminal voltage from 0 to 1 V at 0.2 s and back to 0 V at 1.2 s. Compare the immediate change in current with the finite response time of a membrane gate.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [voltage-clamp-membrane.p](voltage-clamp-membrane.p) and choose **Run File**.

## A circuit with an internal surface

Two conducting blocks have a combined series resistance of 1 Ω. A gate on their common face sets the membrane conductance to $G=0.2+0.8g$ siemens. The opening rate responds to the potential difference across that face. The voltage applied to the whole device includes the drop in the two blocks.

At switch-on the gate is still closed, so the membrane resistance is 5 Ω and the current is 1/6 A. As the gate opens the current increases.

## Release the clamp

The left panel shows the first block at 0.7 s. In the right panel the current is divided by 1 A to share an axis with the opening fraction. At the release time the voltage and current drop to zero, while the gate closes continuously according to

$$
g(t)=g(1.2)\exp[-4(t-1.2)],\qquad t\geq 1.2.
$$

The checks use the post-switch electrical values, the exponential closure law and equal and opposite currents at the interface. The plot connects the reported times with straight segments. The solver handles the two voltage jumps as scheduled events.

This is a scaled circuit model. For a sustained bias see [voltage-gated membrane](../voltage-gated-membrane/README.md).
