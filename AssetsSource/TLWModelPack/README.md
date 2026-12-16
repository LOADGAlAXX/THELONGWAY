# The Long Way — first prop and environment model pack

Source models for the matching Unreal Engine assets in `/Game/TLW/Models`. Rebuild the OBJ/MTL sources with `python3 build_models.py` from this folder. The meshes use centimeter-scale dimensions and a shared sun-faded palette matching the project's starter art.

## Imported Static Meshes

- `SM_TLW_RoadtripWagon` — travel wagon with roof load, bumpers, headlights, windows, and four tires.
- `SM_TLW_BrokenSedan` — abandoned sedan with salvageable body parts and one missing wheel.
- `SM_TLW_Survivor_DisplayPose` — posed low-poly survivor display mesh.
- `SM_TLW_RoadsideHouse`, `SM_TLW_RoadsideShack` — two roadside building silhouettes with timber, roof, windows, door, and foundation.
- `SM_TLW_FuelCan`, `SM_TLW_WaterJerrycan`, `SM_TLW_WaterBottle` — fuel and water containers.
- `SM_TLW_CannedFood`, `SM_TLW_RoadsideCrate` — food and storage props.
- `SM_TLW_SupplyBackpack`, `SM_TLW_Medkit`, `SM_TLW_Toolbox` — survival and repair kit props.
- `SM_TLW_InlineEngine`, `SM_TLW_SpareTire`, `SM_TLW_CarBattery`, `SM_TLW_Bumper`, `SM_TLW_Radiator`, `SM_TLW_MotorOil`, `SM_TLW_SparkPlug` — vehicle repair and salvage props.

All imports are separate Static Mesh assets with generated simple collision. The survivor is not rigged and these are first-pass, stylized low-poly game meshes; they are suitable for blockout and prototype use, with additional rigging, animation, UV/detail, and gameplay setup as follow-up work.
