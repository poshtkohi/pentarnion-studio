"""Stage the 1.1 Windows CAD workers from a CMake build and verify their vendor files."""
import argparse
import hashlib
import json
import math
import os
from pathlib import Path
import shutil
import stat
import subprocess
import tempfile

# The original cad.lock.json covers the full 7.9.3-1 package but does not
# separately list TKMesh. This digest is from ucrt64/bin/libTKMesh.dll
# extracted from the pinned archive (95deeae9...d801aa).
TKMESH = "83936b160e08b5017a3d7f5f19a2b38241c18fddfd2a1f80d553cf79dd38bae1"
RUNTIMES = {
    "libgcc_s_seh-1.dll": ("libgcc", "COPYING.RUNTIME", "COPYING3"),
    "libstdc++-6.dll": ("libstdc++", "COPYING.RUNTIME", "COPYING3"),
    "libwinpthread-1.dll": ("libwinpthread", "COPYING"),
    "libtbb12.dll": ("oneTBB", "LICENSE"),
}
GUIDES = ("geometry-and-meshing.md", "geometry-and-meshing.png", "cad-build.md",
          "unstructured-volume-fem.md", "adaptive-tetrahedral-fem.md")


def digest(path):
    with path.open("rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def checked(root, relative):
    path = root
    rel = Path(relative)
    if rel.anchor or ".." in rel.parts or ":" in str(rel):
        raise ValueError(f"Unsafe CAD path {relative}")
    for part in rel.parts:
        path /= part
        try:
            info = path.lstat()
        except FileNotFoundError:
            continue
        if stat.S_ISLNK(info.st_mode) or getattr(info, "st_file_attributes", 0) & 0x400:
            raise ValueError(f"Reparse path in CAD staging {path}")
    return path


def stage_cad(source, binary, out):
    """Add only the CAD runtime and associated notices to a new release payload."""
    source, binary, out = (Path(p).resolve() for p in (source, binary, out))
    for root in (source, binary):
        if out.is_relative_to(root) or root.is_relative_to(out):
            raise ValueError("The release payload must be separate from source and build inputs")
    files = {}
    hashes = {}

    def add(root, rel, dest, expected=None):
        src = checked(root, rel)
        if not src.is_file():
            raise FileNotFoundError(src)
        actual = digest(src)
        if expected and expected != actual:
            raise ValueError(f"Incorrect vendor file {src}")
        target = checked(out, dest)
        if target.exists() and digest(target) != actual:
            raise ValueError(f"Conflicting CAD file {target}")
        files[dest] = src
        hashes[dest] = actual

    add(source, "third-party/cad.lock.json", "provenance/cad.lock.json")
    lock = json.loads(files["provenance/cad.lock.json"].read_text(encoding="utf-8-sig"))
    packages = {p["directory"]: p for p in lock["packages"]}
    occt, gmsh = packages["occt-sdk"], packages["gmsh"]
    if (lock["schema_version"], occt["version"], gmsh["version"]) != (1, "7.9.3-1", "5.0.0"):
        raise ValueError("Unexpected CAD release versions")
    if occt["sha256"] != "95deeae993aa19c274448df6adf33564d7b56cbf4ddfce8c015e8410d4d801aa":
        raise ValueError("Unexpected OCCT archive digest")

    add(binary, "penta-cad.exe", "bin/penta-cad.exe")
    pinned = dict(occt["installed_sha256"])
    pinned.setdefault("ucrt64/bin/libTKMesh.dll", TKMESH)
    for key, expected in pinned.items():
        if key.startswith("ucrt64/bin/libTK") and key.endswith(".dll"):
            rel = Path(key).name
        elif key.startswith("ucrt64/share/licenses/opencascade/"):
            rel = key.removeprefix("ucrt64/share/")
        else:
            continue
        add(binary, rel, "bin/" + rel, expected)
    for key, expected in gmsh["installed_sha256"].items():
        name = Path(key).relative_to("gmsh-5.0.0-Windows64").as_posix()
        if name != "gmsh.exe" and not name.endswith(".txt"):
            raise ValueError(f"Unexpected Gmsh file {key}")
        rel = "tools/gmsh/" + name
        add(binary, rel, "bin/" + rel, expected)
    if (sum(s.startswith("bin/libTK") for s in files) != 15 or
            sum(s.startswith("bin/tools/gmsh/licenses/") for s in files) != 19 or
            not all("bin/tools/gmsh/" + name in files for name in
                    ("gmsh.exe", "LICENSE.txt", "CREDITS.txt", "README.txt")) or
            not all("bin/licenses/opencascade/" + name in files for name in
                    ("LICENSE_LGPL_21.txt", "OCCT_LGPL_EXCEPTION.txt"))):
        raise ValueError("Incomplete CAD dependency lock")

    vendor = "third-party/windows-deps/ucrt64/"
    for dll, (package, *notices) in RUNTIMES.items():
        add(source, vendor + "bin/" + dll, "bin/" + dll)
        for name in notices:
            suffix = package + "/" + name
            rel = "licenses/cad-runtime/" + suffix
            add(binary, rel, "bin/" + rel, digest(checked(source, vendor + "share/licenses/" + suffix)))
    for name in GUIDES:
        add(source, "docs/" + name, "share/pentarnion-studio/docs/" + name)

    report = {"format": "Pentarnion Studio Windows CAD runtime", "files": hashes,
              "packages": [{k: p[k] for k in ("name", "version", "license", "url", "sha256")}
                           for p in (occt, gmsh)]}
    data = (json.dumps(report, indent=2, sort_keys=True) + "\n").encode()
    manifest = checked(out, "provenance/cad-runtime.json")
    if manifest.exists() and manifest.read_bytes() != data:
        raise ValueError(f"Conflicting CAD manifest {manifest}")
    for rel, src in files.items():
        dest = checked(out, rel)
        if not dest.exists():
            dest.parent.mkdir(parents=True, exist_ok=True)
            with src.open("rb") as stream, dest.open("xb") as target:
                shutil.copyfileobj(stream, target)
            shutil.copystat(src, dest)
        if digest(dest) != hashes[rel]:
            raise ValueError(f"CAD copy failed verification {dest}")
    if not manifest.exists():
        with manifest.open("xb") as f:
            f.write(data)
    return report


def smoke_cad(out):
    """Run both tools using the same restricted PATH and filenames as Studio."""
    root = Path(out).resolve()
    manifest = json.loads((root / "provenance/cad-runtime.json").read_bytes())
    for rel, expected in manifest["files"].items():
        if digest(checked(root, rel)) != expected:
            raise ValueError(f"Staged CAD hash mismatch {rel}")
    with tempfile.TemporaryDirectory(prefix="Studio CAD smoke ") as folder:
        job = Path(folder)
        windows = Path(os.environ["SystemRoot"])

        def run(exe, *args):
            path = root / "bin" / exe
            env = dict.fromkeys(("APPDATA", "HOME", "TEMP", "TMP", "USERPROFILE"), folder)
            env.update(SystemRoot=str(windows), OMP_NUM_THREADS="1",
                       PATH=str(path.parent) + os.pathsep + str(windows / "System32"))
            subprocess.run([str(path), *args], cwd=folder, env=env, timeout=120, check=True,
                           creationflags=subprocess.CREATE_NO_WINDOW)

        request = dict(op="cadbox", rows=0, cols=0, args=[0, 0, 0, 2, 1, 1], points=[], inputs=[])
        (job / "request.json").write_text(json.dumps(request), encoding="ascii")
        run("penta-cad.exe")
        shape = json.loads((job / "shape.json").read_bytes())
        if shape["solids"] != 1 or not math.isclose(shape["volume"], 2.0):
            raise ValueError(f"Unexpected OCCT box {shape}")
        (job / "model.geo").write_text(
            'SetFactory("OpenCASCADE");\nMerge "model.brep";\n'
            'Mesh.MshFileVersion=2.2; Mesh.Binary=0; Mesh.MeshSizeMin=0.25; Mesh.MeshSizeMax=0.25;\n'
            'Mesh 3; Save "mesh.msh";\n', encoding="ascii")
        run("tools/gmsh/gmsh.exe", "model.geo", "-parse_and_exit", "-nopopup", "-nt", "1", "-v", "2")
        lines = (job / "mesh.msh").read_text(encoding="ascii").splitlines()
        elements = lines[lines.index("$Elements") + 2:lines.index("$EndElements")]
        tets = sum(el.split()[1] == "4" for el in elements)
        if not tets:
            raise ValueError("Gmsh returned no tetrahedra")
        return {"box_volume": shape["volume"], "tetrahedra": tets, "files_verified": len(manifest["files"])}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path)
    parser.add_argument("--bin", type=Path)
    parser.add_argument("--out", type=Path, required=True)
    parser.add_argument("--smoke", action="store_true")
    args = parser.parse_args()
    if args.source and args.bin:
        report = stage_cad(args.source, args.bin, args.out)
        print(json.dumps({"files_staged": len(report["files"]), "payload": str(args.out)}))
    elif args.source or args.bin or not args.smoke:
        parser.error("supply --source and --bin for staging, or --smoke for verification")
    if args.smoke:
        print(json.dumps(smoke_cad(args.out)))
