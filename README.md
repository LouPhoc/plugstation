<p align="center">
  <img src="res/icon/PlugStation.png" alt="PlugStation icon" width="256" height="256">
</p>

# PlugStation

PlugStation connects gamepad gameplay to `buttplug.io`-compatible vibrating
devices through the Intiface engine—without requiring game-specific mods.

## Screenshot

![PlugStation screenshot](screen.png)

## How it works

1. PlugStation captures input from a gamepad.
2. It tracks multiple gameplay metrics over time to estimate gameplay intensity.
3. It converts that intensity into an output signal.
4. The Intiface engine uses the signal to control connected devices.

## Requirements

- A game that can be played with a gamepad
- The [Intiface](https://intiface.com/) engine
- A compatible device supported by the `buttplug.io` ecosystem

## Usage

Start the Intiface engine, connect a compatible device, then run PlugStation and play a game with a gamepad. PlugStation uses the gamepad input to generate its intensity-based output.

## Compatibility

PlugStation is intended for games that accept gamepad input. Because it does not rely on game-specific mods, it can work across games as long as their gameplay can be played with a gamepad.

Device compatibility depends on support in the `buttplug.io` ecosystem and the Intiface engine.

## About

PlugStation is a client for [`buttplug.io`](https://buttplug.io/) that links gamepad-based gameplay intensity with device output managed by the Intiface engine.
