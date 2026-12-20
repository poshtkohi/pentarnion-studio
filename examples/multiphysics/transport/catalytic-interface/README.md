# Reaction on an internal catalyst

A catalyst on a shared wall binds substrate from the left and releases product on the right. The intermediate remains on the wall long enough to diffuse along it.

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [catalytic-interface.p](catalytic-interface.p). The first panel shows the product at 2 s. The second compares the amount bound to the catalyst with the amount already released.

## Track the intermediate

Substrate u and product v are volume concentrations in mol/m³. Bound material b is an area concentration in mol/m². With position y in metres, the reaction laws in numerical SI units are

```text
Net binding      = 2 u (0.2 − b) − 0.1 b
Product release  = (0.5 + 2 y) b
```

At most 0.2 mol/m² can bind. The first `mptransfer` removes the net binding rate from the substrate and adds it to the wall. The second removes product from the wall and adds it to the receiving compartment. The release coefficient increases from 0.5 to 2.5 per second between the bottom and top of the wall.

## Test a local prediction and a global one

The probes lie 0.1 m inside the receiver, at y = 0.9 and 0.1 m. The upper probe should show more product. On the wall the occupied fraction should stay between zero and one.

At all saved times the sum of the **three integrated amounts** should remain one mole. Omitting the surface amount would make the system appear to lose material during binding.

To isolate the effect of the spatially varying release rate, replace `0.5+2*y` with `1.5` and compare the two probe values within a mesh-dependent tolerance. See [two-compartment diffusion](../two-compartment-diffusion/README.md) for direct transfer without storage on the wall.
