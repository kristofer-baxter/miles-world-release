"""Generate missing assets in a local source checkout using Unreal Editor."""
from pathlib import Path
import unreal as u

tools = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / "Tools"
for name, script in (("M_Cedar", "MakeMaterial"), ("M_ValeSurface", "MakeSurface"),
                     ("M_ValeWater", "MakeWater"), ("M_FortSight", "MakeFortSight")):
    if not u.EditorAssetLibrary.does_asset_exist("/Game/" + name):
        path = tools / (script + ".py")
        exec(compile(path.read_text(encoding="utf-8-sig"), str(path), "exec"),
             {"__name__": "__main__", "__file__": str(path)})
