# Saving and resuming a reacting mixture

Pause a reaction at 1 s, write its checkpoint, restore it and continue to 2 s. Compare the concentration at every node and saved time from 1 s to 2 s against a second run that never stopped.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [simulation-restart.p](simulation-restart.p) and choose **Run File**.

## File handling

Run the example in a writable directory. It checks that `interrupted-reaction.mpstate` does not exist before saving. After `mpload` reads the checkpoint into memory, the script removes the file it created. A pre-existing file causes the example to stop without overwriting it.

## Why the two rate changes matter

| Interval (s) | Decay rate (s⁻¹) |
| --- | --- |
| 0 to 0.4 | 0.2 |
| 0.4 to 1.4 | 2 |
| 1.4 to 2 | 0.1 |

The restart must preserve the rate set at 0.4 s and apply the pending event at 1.4 s. The insulated square loses material only through the reaction. Its final amount must equal the measured initial amount times $\exp[-(0.2\cdot0.4+2\cdot1+0.1\cdot0.6)]=e^{-2.14}$.

The left panel displays the resumed spatial field at 2 s. The right panel joins the original and restarted amount histories. Restarting BDF can change the internal step sequence, so the script checks numerical agreement within a tolerance.

See also [stationary-to-transient studies](../stationary-to-transient/README.md).
