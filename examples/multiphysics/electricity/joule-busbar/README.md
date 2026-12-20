# Joule heating in a bent busbar

A 10 mV potential difference drives current around a right-angle bend. The terminals stay at 300 K. Where does the metal become hottest?

Open [project.pprj](project.pprj) in Pentarnion Studio and choose **Run File** on [joule-busbar.p](joule-busbar.p).

## Follow the power

- The metal is 2 mm thick and 10 mm wide. The 40 mm by 30 mm rectangle loses a 30 mm by 20 mm corner, leaving a volume of 1.2 × 10⁻⁶ m³.
- `electric_currents` solves the potential with conductivity 5 × 10⁷ S/m. `heat_transfer` uses a thermal conductivity of 200 W/(m·K).
- `joule_heating` deposits electrical losses locally. The input power equals the sum of nodal potential times supplied current. The script compares this independent terminal measurement with both the generated heat and heat leaving the two cooled ends.

## Check temperature independently

Write V for potential in volts. With constant conductivities the potential satisfies Laplace's equation. Applying the Laplacian to V(0.01 − V) gives −2|∇V|². This gives the exact temperature relation

```text
T = 300 + (σ / (2k)) V(0.01 − V).
```

The extra term vanishes at both terminals. Its normal derivative vanishes on the insulated edges. It predicts a maximum of **303.125 K** wherever V = 5 mV, even in the bent geometry. The script compares temperatures with this expression evaluated using the numerical voltage at every node.

These results came from three local Windows runs. The mesh size is the target length passed to `cadmesh`.

| Mesh size (mm) | Power (W) | Maximum nodal discrepancy (K) |
| ---: | ---: | ---: |
| 2.0 | 1.80861 | 0.00509 |
| 1.4 | 1.80470 | 0.00353 |
| 1.0 | 1.80275 | 0.00234 |

## Read the plots

The centreline starts at the left terminal and turns upwards at 35 mm. Its total length is 60 mm. Selection boxes use the CAD coordinates in millimetres. Probes take metres, so the script converts the path before sampling.

Try a mesh size of 1 mm. Check the total power and centreline temperature before interpreting the peak power density. The sharp inside corner concentrates current and makes local peaks sensitive to mesh resolution.

For heat generated specifically at electrical joints, see [resistive contact heating](../resistive-contact-heating/README.md).
