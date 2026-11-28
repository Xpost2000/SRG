# SPDX-License-Identifier: GPL-3.0-or-later

import bpy
import struct
import subprocess
from bpy_extras.io_utils import ExportHelper
from bpy.props import StringProperty, IntProperty
from bpy.types import AddonPreferences, Operator

from .srgmesh_blender_export_script import do_srg_export


class SRGExportPreferences(AddonPreferences):
    bl_idname = __package__

    img2tim_path: StringProperty(
        name="img2tim executable",
        description="Select toolchain-win64/bin/img2tim.exe in your SRG checkout",
        subtype='FILE_PATH',
    )

    def draw(self, context):
        self.layout.prop(self, "img2tim_path")


class ExportSomeData(Operator, ExportHelper):
    """Export the active mesh to the SRG game format"""
    bl_idname = "export_srg.mesh"
    bl_label = "Export SRG Mesh"
    filename_ext = ".bin"

    filter_glob: StringProperty(default="*.bin", options={'HIDDEN'})

    unit_size: IntProperty(
        name="Mesh Unit Size",
        description="Scaling factor used for the mesh",
        default=150,
        min=1,
    )

    @classmethod
    def poll(cls, context):
        obj = context.active_object
        return obj is not None and obj.type == 'MESH' and obj.mode == 'OBJECT'

    def execute(self, context):
        preferences = context.preferences.addons[__package__].preferences
        try:
            do_srg_export(
                self.filepath,
                self.unit_size,
                bpy.path.abspath(preferences.img2tim_path),
            )
        except (OSError, ValueError, RuntimeError, struct.error,
                subprocess.CalledProcessError) as error:
            self.report({'ERROR'}, str(error))
            return {'CANCELLED'}
        return {'FINISHED'}


def menu_func_export(self, context):
    self.layout.operator(ExportSomeData.bl_idname, text="SRG Mesh (.bin)")


def register():
    bpy.utils.register_class(SRGExportPreferences)
    bpy.utils.register_class(ExportSomeData)
    bpy.types.TOPBAR_MT_file_export.append(menu_func_export)


def unregister():
    bpy.types.TOPBAR_MT_file_export.remove(menu_func_export)
    bpy.utils.unregister_class(ExportSomeData)
    bpy.utils.unregister_class(SRGExportPreferences)
