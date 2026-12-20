# Uptake in a core-shell particle

A reservoir loads a coated particle from the outside. The northern side receives a larger prescribed concentration than the southern side. How much of this variation reaches the inner core?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [core-shell-particle.p](core-shell-particle.p). The first panel reveals the core at 1 s by displaying only its result. The second tracks two probes inside it.

## Drive a time-dependent boundary

The sphere has an outer radius of 1 m and a core radius of 0.5 m. The outer concentration in mol/m³ is prescribed by the following formula, with z in metres and t in seconds.

```text
v(z,t) = (1 + 0.5 z) (1 − exp(−3 t))
```

Both volume fields start at zero. The coating diffuses at 0.35 m²/s, the core at 0.12 m²/s. A permeability of 0.4 m/s multiplies the local coating concentration minus the core concentration. A positive transfer enters the core.

## Compare four probes

At z = +1 m and −1 m the samples should follow exactly 1.5 and 0.5 times the prescribed ramp. The two interior probes lie on the same axis at z = +0.35 m and −0.35 m. Their response depends on the diffusion through the coating, the transfer at the joint and the diffusion within the core.

The upper interior probe should end above the lower one. The mean core concentration should lag the mean coating concentration. The signed exchange rates must cancel. The reservoir supplies material through the prescribed outer surface, so the total amount inside the particle increases. `balance_history` includes the supply required to impose the boundary data.

Compare with [two sealed compartments](../two-compartment-diffusion/README.md), where there is no external source.
