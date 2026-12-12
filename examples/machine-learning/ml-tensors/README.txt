Optional ML tensor devices

Open project.pprj and run tensor-devices.p with a CPU or CUDA ML profile.
The script starts with "auto". Set requested_device to "cpu" or "cuda:0"
to require a particular backend. mlinfo reports where the product resides.
The script checks a small matrix product, demonstrates trailing bias
broadcasting and recovers a quaternion tensor with its basis intact.

See docs/ml-tensors.md for installation, device diagnostics and tests.
