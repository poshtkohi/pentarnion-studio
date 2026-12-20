# Windows 1.1 packaging sources

This directory contains the launcher, lifecycle handlers, CAD worker staging, payload audit and native SDK sources. To compile the desktop program, see the build documentation in the parent directory. Packaging additionally uses a separately verified compiler, SDK and dependency inventory, Inno Setup and four final PDF guides.

Python runs the build scripts on the build machine. Studio runs without a bundled Python interpreter or wheels. The Python export helper uses the recipient's Python environment. The optional ML and Lean runtimes are separate downloads.

See RELEASE-NOTES.txt for installation instructions and LICENSE-NOTICES.txt for component information.
