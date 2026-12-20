# Three-state membrane channel

The channel starts closed, opens and then becomes inactive. Both forward rates are 0.4 per millisecond and both reverse rates vanish. Only the open state conducts current.

Open [project.pprj](project.pprj), select [membrane-markov.p](membrane-markov.p) and choose **Run File** for both plots. In **Modelling → Open from Editor**, choose **Run Checks** to inspect the fields and verification output.

## Check the probability law

For equal rates $k$, the closed fraction is $e^{-kt}$ and the open fraction is $kt e^{-kt}$. The remaining channels are inactive. The open fraction peaks at $1/e$ after 2.5 ms and reaches $4e^{-4}$ at 10 ms.

The script checks the peak, final value and total probability. The second panel shows how changing channel occupancy affects the voltage. The transition rates in this example are independent of voltage, so the analytic probability check still holds when you change `g_max`.
