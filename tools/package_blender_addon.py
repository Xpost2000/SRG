"""Run with Python to build dist\\srg_mesh_export-1.0.0.zip.

In Blender: Preferences > Get Extensions > top-right menu > Install from Disk.
Select the ZIP, then set img2tim executable in the add-on preferences to wherever img2tim is installed
"""

from pathlib import Path
import tomllib
from zipfile import ZipFile, ZIP_DEFLATED


def main():
    tools = Path(__file__).resolve().parent
    manifest = tools / "srg_blender_manifest.toml"
    metadata = tomllib.loads(manifest.read_text(encoding="utf-8"))
    output = tools.parent / "dist" / f"{metadata['id']}-{metadata['version']}.zip"
    output.parent.mkdir(exist_ok=True)
    with ZipFile(output, "w", compression=ZIP_DEFLATED) as archive:
        archive.write(manifest, "blender_manifest.toml")
        archive.write(tools / "srg_file_export_operator.py", "__init__.py")
        archive.write(tools / "srgmesh_blender_export_script.py",
                      "srgmesh_blender_export_script.py")
        archive.write(tools / "bin_helpers.py", "bin_helpers.py")
    print(output)


if __name__ == "__main__":
    main()
