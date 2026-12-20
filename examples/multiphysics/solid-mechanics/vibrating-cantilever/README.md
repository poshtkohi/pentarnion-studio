# Free vibration of a cantilever

Open [project.pprj](project.pprj) in Pentarnion Studio and run [vibrating-cantilever.p](vibrating-cantilever.p) with **Run File**.

The beam starts straight and moves upwards. The prescribed initial velocity grows quadratically from the clamp to 0.1 m/s at the tip. There is no applied load after release.

## Follow the energy

The fifth frame shows the beam at 0.5 s. Its displacement is magnified five times for display. At release the energy is entirely kinetic. As the beam bends, part of that energy is stored as elastic strain. The two columns of `energy_history` hold these energies in joules.

The script uses quadratic plane-stress elements. The mass and stiffness coefficients of Rayleigh damping are 0.4 per second and 0.001 s. The generalized-alpha spectral radius of 0.7 adds numerical damping primarily at high frequencies. The checks require a positive strain energy at 0.5 s and a lower total energy after four seconds.

## Try an energy check

Set both damping coefficients to zero and `spectral_radius` to 1 for average-acceleration Newmark integration. Replace the final energy-loss check with a comparison of the initial and final total energies. They should agree up to numerical error in this linear example.
