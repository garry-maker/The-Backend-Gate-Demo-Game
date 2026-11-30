# The Backend Gate Demo Game

<p align="center">
  <strong>A Doom-style demo game powered by a custom C++ engine.</strong>
</p>

<p align="center">
  Built with C++17 · DirectX 11 · CMake
</p>

---

## About

**The Backend Gate Demo Game** is an open-source game development project written in C++.

The project includes a custom engine called **GarryCatEngine**, built around DirectX 11, with separate engine and game source code.

The goal is to develop a standalone Windows game while exploring low-level game development, rendering, audio, assets, and gameplay systems.

## Technologies

- C++17
- DirectX 11
- CMake 3.20+
- Windows SDK
- Win32 API

## Project Structure

```text
The-Backend-Gate-Demo-Game/
│
├── engine/
│   ├── include/
│   └── src/
│       ├── Assets.cpp
│       ├── Audio.cpp
│       ├── Engine.cpp
│       ├── Weapon.cpp
│       └── World.cpp
│
├── game/
│   └── src/
│       ├── main.cpp
│       ├── mainmenu.cpp
│       ├── autosave.cpp
│       ├── background.cpp
│       ├── MapGenerator.cpp
│       ├── GameRenderer.cpp
│       ├── npc/
│       └── render/
│
├── CMakeLists.txt
├── README.md
└── LICENSE
```

## Engine Components

The source code includes:

- **Engine:** Core engine implementation.
- **Assets:** Asset management.
- **Audio:** Audio-related systems.
- **World:** World management.
- **Rendering:** Game rendering and shaders.
- **Map Generator:** Map generation code.
- **NPC:** Non-player character code.
- **Autosave:** Save-related functionality.

## Building From Source

### Requirements

- Windows
- Visual Studio with Desktop development with C++
- Windows SDK
- CMake 3.20 or newer

### Compile

Clone the repository:

```bash
git clone https://github.com/garry-maker/The-Backend-Gate-Demo-Game.git
```

Enter the project directory:

```bash
cd The-Backend-Gate-Demo-Game
```

Generate the build files:

```bash
cmake -S . -B build -A x64
```

Compile in Release mode:

```bash
cmake --build build --config Release
```

The executable target is named `thebackendgatedemo`.

## Engine Configuration

The project supports two engine linking configurations:

- Static engine linking (enabled by default).
- Shared engine linking (`engine.dll`).

## Contributing

Contributions, suggestions, and bug reports are welcome!

Feel free to explore the source code and help improve the project.

## License

This project is licensed under the MIT License.

---

<p align="center">
  Made with C++ by <strong>garry-maker</strong>
</p>
