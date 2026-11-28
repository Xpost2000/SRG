bl_info = {
    "name": "Export SRG Mesh Format",
    "blender": (2, 80, 0),
    "category": "Import-Export",
}
import bpy;
import os;
import sys;
import subprocess;
from pathlib import Path;

#
# stupid little preamble cause of the way the blender virtual paths work...
#
blend_path = bpy.data.filepath;
blend_path = Path(blend_path).parent;
tools_path = Path(blend_path.parent) / 'tools';
toolchain_path = Path(blend_path.parent) / 'toolchain-win64';
if tools_path not in sys.path:
    sys.path.insert(0, str(tools_path));
    
from srgmesh_blender_export_script import do_srg_export;

def write_some_data(context, filepath, unit_size):
    do_srg_export(filepath, unit_size);
    return {'FINISHED'}


# ExportHelper is a helper class, defines filename and
# invoke() function which calls the file selector.
from bpy_extras.io_utils import ExportHelper
from bpy.props import StringProperty, BoolProperty, IntProperty;
from bpy.types import Operator


class ExportSomeData(Operator, ExportHelper):
    """This appears in the tooltip of the operator and in the generated docs"""
    bl_idname = "export_srg.mesh"  # Important since its how bpy.ops.import_test.some_data is constructed.
    bl_label = "Export SRG Game Mesh Format"

    # ExportHelper mix-in class uses this.
    filename_ext = ".bin"

    filter_glob: StringProperty(
        default="*.bin",
        options={'HIDDEN'},
        maxlen=255,  # Max internal buffer length, longer would be clamped.
    )

    # List of operator properties, the attributes will be assigned
    # to the class instance from the operator settings before calling.
    unit_size: IntProperty(
        name="Mesh Unit Size",
        description="This is the scaling factor used for the mesh. If unsure, leave at default.",
        default=150,
    )

    def execute(self, context):
        return write_some_data(context, self.filepath, self.unit_size)

def menu_func_export(self, context):
    self.layout.operator(ExportSomeData.bl_idname, text="SRG Mesh Export Operator")

def register():
    bpy.utils.register_class(ExportSomeData)
    bpy.types.TOPBAR_MT_file_export.append(menu_func_export)


def unregister():
    bpy.utils.unregister_class(ExportSomeData)
    bpy.types.TOPBAR_MT_file_export.remove(menu_func_export)


if __name__ == "__main__":
    register()

    # Test call.
    # bpy.ops.export_test.some_data('INVOKE_DEFAULT')
