# A heater with a temperature cutoff

Turn off a distributed heater when the mean temperature crosses 305 K from below. The switch time is unknown when the simulation starts.

Open [project.pprj](project.pprj) in Pentarnion Studio. Select [threshold-controlled-heater.p](threshold-controlled-heater.p) and choose **Run File**.

## Predict the event

The sheet has insulated edges and unit volumetric heat capacity. Its initial temperature varies linearly from 298 to 302 K with a mean of 300 K. Internal diffusion redistributes heat without changing the mean.

While the heater supplies 10 W/m³, linear cooling to 300 K gives a spatial mean of $310-10e^{-t}$ K. The increasing threshold crossing therefore occurs at

$$
t_*=\ln 2 \approx 0.693147\ \mathrm{s}.
$$

Setting the heater power to zero at that instant gives the subsequent mean $300+5e^{-(t-t_*)}$ K. The downward crossing does not trigger the event because `direction=1` selects increasing crossings.

## Compare local and mean values

The left panel shows the sheet at 0.7 s. Some nodes are already below the limit while others are above it. The right panel shows the mean at 0.05 s intervals. The event occurs between saved times. The script checks the more precise time in `event_times` and the final temperature against the analytical prediction.

For a prescribed switching schedule see [pulsed Joule heating](../../electricity/pulsed-joule-heating/README.md).
