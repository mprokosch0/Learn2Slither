# Learn2Slither

A reinforcement-learning project where an agent learns to play Snake using
**Q-learning** with a Q-table. The graphical display is built with
[minilibx-linux](https://github.com/42paris/minilibx-linux).

![Screenshot](./Screenshots/Titlescreen.png)
![Screenshot](./Screenshots/Selectscreen.png)
![Screenshot](./Screenshots/Gamescreen.png)

## Features

- Q-learning agent with a Q-table
- Graphical display with minilibx
- Training mode and play mode
- Save / load of trained models

## How it works

- **State**: what the snake sees in the 4 directions from its head
- **Actions**: up, down, left, right
- **Rewards**: positive for a green apple, negative for a red apple,
  a wall or itself, small penalty per step
- **Learning**: the Q-table is updated with the Bellman equation
  (learning rate, discount factor and exploration rate are configurable)

## Requirements

- Linux only
- C++20 compiler (g++ 10+ or clang 10+)
- `make`
- X11 development libraries (needed by minilibx):

```bash
sudo apt install libx11-dev libxext-dev zlib1g-dev
```

## Installation

```bash
git clone https://github.com/mprokosch0/Learn2Slither.git
cd Learn2Slither
make
```

## Usage

```bash
./Learn2Slither
```

## Credits

### Textures

Textures by [lazy-fox](https://lazy-fox.itch.io/) 
from [itch.io](https://itch.io/), 
licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).

### Libraries

- [minilibx-linux](https://github.com/42paris/minilibx-linux) by 42 Paris

## License

The source code is released under the MIT License. Textures are subject to
their own licenses, listed above.
See [LICENSE](LICENSE).
