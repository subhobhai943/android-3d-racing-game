# Game Assets

All 3D models are verified glTF 2.0 binary (`.glb`) files optimized for mobile OpenGL ES 3.0.

## Car Models (`models/cars/`)

Sourced from [scitizia-frota-64](https://github.com/kayquer/scitizia-frota-64) (**CC0 1.0 Universal**):

- `sports_car.glb` — Redemoinho 22 (C6 Rally Coupe, 1994)
- `rally_coupe.glb` — Basalto 16 (C5 Rally Coupe, 1995)
- `muscle_car.glb` — Trovao 4T (C4 Rally Sedan, 1992)
- `offroad_car.glb` — Serrote 32 (C7 Off-Road Coupe, 2009)
- `classic_car.glb` — Dengo 1.6 (C1 Classic Coupe, 1977)

Each model embeds PNG textures (body livery, wheels, license plate) and PBR base colors.

## Track & Environment Models (`models/tracks/`)

Sourced from [KenneyNL/Starter-Kit-Racing](https://github.com/KenneyNL/Starter-Kit-Racing) (**MIT License**):

- `finish_arch.glb` — Start/finish gantry arch
- `tree_cluster.glb` — Trackside forest scenery
- `tents.glb` — Paddock tents and spectator area
- `track_straight.glb` — Straight track module
- `track_corner.glb` — Corner track module
- `Textures/colormap.png` — Shared color palette texture

## Textures (`textures/`)

- `tracks/asphalt.png` — Procedural tileable asphalt with curbs, lane lines, and dashed centerline (MIT)
- `tracks/barrier.png` — Procedural red/white concrete barrier wall texture (MIT)
- `tracks/finish_line.png` — Procedural checkered start/finish line texture (MIT)
- `tracks/grass.jpg` — Grass terrain texture from Three.js examples (MIT, resized to 512x512)
- `cars/carbon_fiber.png` — Carbon fiber weave from Three.js examples (MIT)
