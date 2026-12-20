# Studio 1.1 handbooks

Read the [four PDF guides](../docs/guides/) or [download individual copies](https://github.com/poshtkohi/pentarnion-studio/releases/tag/v1.1.0).

## Earlier guide sources

The editable Quick Start and Theory and Programming Language Fundamentals sources
are in `source/`. They describe the Studio 0.2 source profile. This public authoring
copy omits references to unpublished private manuscripts; the mathematical
conventions remain documented by `language.txt`, `specs/` and the implementation.

These earlier sources do not generate the four 1.1 handbooks. No unpublished paper or personal dataset
is included here. This source curation is not a numerical validation of every example.

To create editable DOCX files, install Python, `python-docx` and `lxml`, then run
`python source/build_documents.py`. Outputs go to `source/output/`. Equations remain
native OMML. Export the resulting files to PDF with an appropriately licensed Word
or LibreOffice installation; inspect every page and refresh contents/cross-reference
fields after edits. No proprietary renderer or Codex runtime is required by Studio.

To check all complete listings against a built matching Studio checker, use
`python source/check_examples.py --checker PATH_TO_PENTA_CHECK`. Run generated
examples only after reviewing them and selecting appropriate CPU/time limits.
