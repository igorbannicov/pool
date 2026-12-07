# Imports Models/*.fbx to /Game/Table. Run like make_materials.py.
import glob
import os

import unreal

folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Models")
tasks = []
for path in glob.glob(os.path.join(folder, "*.fbx")):
    task = unreal.AssetImportTask()
    task.filename = os.path.abspath(path)
    task.destination_path = "/Game/Table"
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)

for name in sorted(os.path.splitext(os.path.basename(t.filename))[0] for t in tasks):
    asset = unreal.load_asset("/Game/Table/" + name)
    box = asset.get_bounding_box() if asset else None
    unreal.log_warning("TABLE %s %s %s" % (name, box and box.min, box and box.max))
