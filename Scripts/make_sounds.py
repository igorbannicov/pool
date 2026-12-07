# Imports Sounds/*.wav to /Game/Sounds. Run like make_materials.py.
import glob
import os

import unreal

folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "Sounds")
tasks = []
for path in glob.glob(os.path.join(folder, "*.wav")):
    task = unreal.AssetImportTask()
    task.filename = os.path.abspath(path)
    task.destination_path = "/Game/Sounds"
    task.automated = True
    task.replace_existing = True
    task.save = True
    tasks.append(task)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
