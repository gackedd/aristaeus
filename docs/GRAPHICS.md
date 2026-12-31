# Graphics, input and sound

Needs raylib, installed once.

**Mac** (with Homebrew): `brew install raylib`

**Ubuntu, or Windows through WSL:**

    sudo apt install build-essential git cmake libasound2-dev libx11-dev libxrandr-dev libxi-dev \
      libgl1-mesa-dev libglu1-mesa-dev libxcursor-dev libxinerama-dev libwayland-dev libxkbcommon-dev
    git clone https://github.com/raysan5/raylib.git
    cd raylib && mkdir build && cd build
    cmake -DBUILD_SHARED_LIBS=ON ..
    make && sudo make install && sudo ldconfig

## A window
    window(800, 600, "My game")
    while running() do
      begin_frame("black")
      circle(400, 300, 20, "yellow")
      end_frame()
    end

## Functions
| Call | Does |
|---|---|
| `window(w, h, title)` | open the window (60 frames per second) |
| `running()` | false once the window is closed or Escape is pressed |
| `begin_frame(color)` / `end_frame()` | draw between these |
| `frame_time()` | seconds the last frame took |
| `rect(x, y, w, h, color)` / `circle(x, y, r, color)` | shapes |
| `text(string, x, y, size, color)` | writing |
| `image(path, x, y)` | draw a PNG |
| `play_sound(path)` | play a WAV or OGG |
| `key_down(key)` / `key_pressed(key)` | held / just pressed |
| `mouse_x()` `mouse_y()` `mouse_down()` | mouse (left button) |

Colors: black white red green blue yellow orange purple pink gray brown.
Keys: a-z, 0-9, up, down, left, right, space, enter, escape.

Also available without raylib: `random(low, high)` (whole number, both included)
`clock_seconds()` and `wait(seconds)`.



## Sprites and animation
`sprite(path, frame, frame_width, frame_height, x, y, angle, scale)` draws one frame of a
sprite sheet, centred on x,y and rotated by `angle` degrees. To animate, change `frame`:

    sprite("hero.png", to_int(clock_seconds() * 8) % 4, 32, 32, x, y, 0, 2)

## 3D
Call between `begin_frame` and `end_frame`. y is up.

    begin_3d(6, 6, 6, 0, 0, 0)        -- camera position, then what it looks at
    grid(10, 1.0)
    cube(0, 0.5, 0, 1, 1, 1, "red")   -- position, size, color
    sphere(2, 0.5, 0, 0.5, "blue")    -- position, radius, color
    end_3d()

Model files are drawn with `model()` (see below). There is no lighting or physics.

## Two-player networking (does not need raylib)
| Call | Does |
|---|---|
| `net_host(port)` | wait for one player on this computer |
| `net_host_public(port)` | wait for one player from any machine |
| `net_join(address, port)` | connect; false if it fails |
| `net_connected()` | is the other player there |
| `net_send(text)` | send one line of text |
| `net_receive()` | next message, or "" if none yet |

To play across a network the host uses `net_host_public` and the other player joins the host's IP address. Playing over the internet
needs port forwarding or a VPN. Messages are not encrypted, so never send private data, and
treat what arrives as untrusted. Under WSL, other computers may not be able to reach a host.

## More colors and shapes
Any color can also be `"#rrggbb"`, `"#rrggbbaa"` (with transparency) or `rgb(r, g, b)`.

| Call | Does |
|---|---|
| `line(x1, y1, x2, y2, color)` | 2D line |
| `text_width(text, size)` | width in pixels, for centering |
| `line3d(x1, y1, z1, x2, y2, z2, color)` | 3D line |
| `cylinder(x, y, z, top_radius, bottom_radius, height, color)` | from its base; top 0 makes a cone |
| `model(path, x, y, z, scale, angle)` | draw a 3D model file (.obj, .glb), turned around y |

There are still no lights or shadows.

## Fonts and mouse
`text_font(path, text, x, y, size, color)` draws with a .ttf or .otf font.
`mouse_clicked()` is true on the frame the left button goes down, `mouse_right()` while the
right button is held, and `mouse_wheel()` gives the scroll amount.
