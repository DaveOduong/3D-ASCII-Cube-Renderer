# 3D ASCII Cube Renderer

A C-based graphics project that renders a rotating 3D cube in the terminal using ASCII characters, mathematical transformations, and real-time shading.

<img width="385" height="356" alt="image" src="https://github.com/user-attachments/assets/9b223d5e-984a-4548-a330-c02074ea0e2b" />


### How It Works
- Rotates the cube along three axes using trigonometric calculations.
- Projects 3D coordinates onto a 2D terminal display.
- Uses a Z-buffer to handle depth and hide invisible surfaces.
- Simulates directional lighting to create realistic shading.
- Converts surface brightness into different ASCII characters.
- Continuously redraws frames to create smooth animation.
- Automatically adjusts rendering dimensions to the terminal size.

### Technologies
- C (Standard Library)
- Mathematical functions (`math.h`)
- Windows API and POSIX system calls
- ANSI terminal escape sequences

### Controls
- **Q** – Quit the animation.
