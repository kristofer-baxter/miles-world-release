# Miles’ World

**Alpha 1.5.1 · Windows x64 · Unreal Engine 5.9**

![An Explore player holding cedar boards beside a pond and a cottage](Design/Lake.png)

Build a bridge across Lantern Lake. Bring a fox along to scout the far bank. By nightfall, a village you passed may have sent hunters after the very relic you are looking for.

**Miles’ World** is a family-built block adventure for one player or up to eight on a trusted home network. Each seed gives you a new landscape. Villages keep building, exploring and competing while you play.

| Pick a start | Your first goal |
| --- | --- |
| **Explore** | Try all the equipment. Assemble a spinning machine or catch a companion. Enemies leave you alone. |
| **Survive** | Gather supplies, craft a shield and make it through the night. Befriend a town or race its hunters to a crypt. |
| **Challenges** | Fortify the heart before the timer runs out. Defend it solo or split building, fighting and repairs with friends. |

[Playtest guide](PLAYTEST.md) · [Contribute](CONTRIBUTING.md)

| Start here | Try next |
| --- | --- |
| ![First steps at Lantern Lake](Design/Steps.png) | ![Challenge selection with build times and wave counts](Design/Challenges.png) |
| Pick **First steps** to learn in Explore. | Try **First watch** for a two-minute build and two waves. |

## Before you download

[**Download the Windows installer**](https://github.com/kristofer-baxter/miles-world-release/releases/latest/download/MilesWorld-Setup.exe) · [SHA-256](https://github.com/kristofer-baxter/miles-world-release/releases/latest/download/MilesWorld-Setup.exe.sha256) · [Release notes](https://github.com/kristofer-baxter/miles-world-release/releases/latest)

The free alpha is unsigned. Windows may show an unknown publisher. Compare the checksum and back up `%LOCALAPPDATA%\MilesWorld\Saved\SaveGames` before installing. Run **MilesWorld-Setup.exe**, then open **Miles’ World Alpha** from Start. Setup includes the Microsoft Visual C++ runtime. You only need development tools to build from source.

See [what’s included](#edition-differences) for differences from the private build.

The original game code and accompanying documentation are available under the [MIT License](LICENSE). Building from source requires a separate Unreal Engine installation. See [the scope of the license](NOTICE.md) for exclusions.

## Build from source on Windows x64

1. Install Unreal Engine 5.9 through the Epic Games Launcher under [Epic's Unreal Engine terms](https://www.unrealengine.com/eula/unreal). Keep the bundled Python Script and Editor Scripting Utilities plugins installed.
2. In Visual Studio Installer, import the included `.vsconfig` for Visual Studio 2022. It selects C++ game and desktop tools and the Windows SDK.
3. Clone the repository or extract the whole source tree to a short writable path such as `C:\Games\MilesWorld`. Keep `Source/MilesWorld/SourceEdition.txt` in place. In PowerShell from that folder run

```powershell
.\Tools\SourceBuild.ps1 -Play
```

For a custom installation add `-Engine "D:\Epic Games\UE_5.9"`. The first run compiles the editor module, generates four materials in Content, and may spend several minutes compiling shaders. Run the same command again after editing code. After the first build, open `MilesWorld.uproject` to work in the editor. The entry map is empty until you press Play. Close the game and editor before rebuilding. If generation fails, see `Saved/Logs` and check the plugin and engine versions. No separate Python, Git LFS, model or media download is required.

## Your first five minutes

1. Pick **First steps** on your first launch. Use **Esc → Settings & more** to hide the guide or bring it back in Explore.
2. Aim down at grass. Hold left click to break it, then right click a block face to build.
3. Aim at a nearby animal and press **Z**. Open **O** to see your collection.
4. Press **K** and choose a village. Talk to a villager with **X**. Ask about trade. When tensions rise, you can request peace without any AI service.
5. Use **Tab** to find machines. Place a motor touching a switch. Aim at the switch and press **X**. Go back to blocks and use **F6** to choose a lantern for nightfall.

Choose **New world** to try another seed. **Saved worlds** lets you make an independent copy before you experiment.

## Controls

| Action | Keyboard and mouse |
| --- | --- |
| Move, look, jump | WASD or arrows, mouse, Space |
| Fly outside challenges | F, then Space to rise and Ctrl to descend |
| Switch trays and choose an item | Tab, then 1–9. F6 expands the current tray |
| Break or attack, place a block | Left click, right click |
| Use a switch or talk | X |
| Craft, guard, repair | C, hold R, J |
| Catch, collect, summon | Z, O, Y |
| Change stance or command a move | T with a companion, tap or hold L |
| Skip time in Explore | Shift+T |
| Villages, network, menu | K, F9, Esc |

### Try the new equipment

Find **Practice target** under the block grid with **E**. Place it, then switch to Weapons. Try a spear lunge with **5**, a violet beam with **7**, and a two-handed maul swing with **8**. Hold the attack button to chain swings. Two-handed weapons trade shield protection for reach or impact.

In Survive, craft the staff with two wood, two wild shards and a ruby. A mob defeat that awards wild shards restores 5 HP once, up to 100. The continuous red bar is yours. Watch the target bar beneath it to time your next hit.

### Bring a companion

Open **Companions** with O or D-pad Down. Invite an animal with B, aim and left-click to throw. Choose a caught friend and press 1 through 4 to pick a favorite. Y summons or recalls your friend and L in the collection uses the favorite. On a Switch-style controller in the menu, use Up or Down to select a friend, Left or Right to pick a favorite, A to summon, and R to use the move. ZR throws an aimed cube.

**During play**, tap **L** (keyboard or left shoulder) for contextual help. Hold it and aim with the mouse or right stick, then release to command a move. Return to center to cancel. Solo play slows down while choosing. LAN play stays at normal speed. Only the host controls a companion.

In **Companions**, press **T** or click the right stick to cycle Guardian (intercept), Hunter (pursue), Support (heal early), Explorer (scout) and Stay (guard this spot). Each friend remembers its stance. All four moves recharge separately. Five useful uses earn a mastery pip, up to four per move. The mint bar shows health. In Survive, fight together to fill the gold bond bar and choose the top of the wheel to unleash a family ability.

### Defend a fort

In challenges, nearby defenses fade around your crosshair so you can spot enemies through the fort. Solid blocks still stop attacks. Leave gaps for archers. Each player sees the effect from their own viewpoint.

## Play together

**LAN worlds are editable by anyone on the same subnet while hosting.** Use F9 on a trusted private network only. Use Alpha 1.5.1 on every PC. Start hosting with **F9 → Open this world to LAN**. Older LAN sessions are incompatible. Up to seven guests on matching builds can join. The title screen automatically looks for games on private network interfaces. Choose **Join** under **Play together**, or press **Right**, select a game and press **Enter** or controller **A**. The panel appears when a compatible game has space. **Local network** also lists sessions. Looking for games keeps your own world private until you open it to LAN. Discovery uses UDP 42765 and play uses TCP 42765. Keep the ports off the public internet. The host owns the world and guest characters are temporary. Back up `Saved/SaveGames` before testing.

## Where to start in the code

| System | Entry points |
| --- | --- |
| Controls and game loop | [Vale.cpp](Source/MilesWorld/Vale.cpp) |
| Weapon arcs and contact timing | [StrikeMotion.h](Source/MilesWorld/StrikeMotion.h) and [ArmoryTest.cpp](Source/MilesWorld/ArmoryTest.cpp) |
| Companion interactions | [Companions.cpp](Source/MilesWorld/Companions.cpp) |
| Menus and HUD | [Interface.cpp](Source/MilesWorld/Interface.cpp) |
| Host and guest messages | [Camp.cpp](Source/MilesWorld/Camp.cpp) |

## Check your changes

```powershell
.\Tools\SourceBuild.ps1 -Smoke
```

This launches the game offscreen on a graphics-capable PC and checks guide progress, offline peace requests and fresh title, gameplay, guide, council and challenge screenshots in Saved. Inspect them for rendering issues. The test does not cover multiplayer or audio.

## Edition differences

Game logic, procedural terrain, meshes, music synthesis and material generators are included. The source edition uses a text title and countdown effects. Recorded voices, animal recordings, the classic soundtrack, cover art, local AI chat, and Apple TV streaming are omitted. Some settings for those features may still be visible.

## What we want to improve next

- **First session** — find the places where a new player needs to ask for help.
- **Co-op** — check discovery and challenge balance with different PCs on the same network.
- **Worlds** — test larger saves and improve recovery from interrupted writes.
- **Performance** — measure launch time, busy villages and large battles on more hardware.

See [notices](NOTICE.md), [contributing](CONTRIBUTING.md) and [security](SECURITY.md).
