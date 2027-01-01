import time
import tkinter as tk
import mss
from PIL import Image, ImageOps

WIDTH, HEIGHT = 128, 64
FPS = 10
DURATION_SEC = 5  # 5 sec * 10 FPS = 50 frames (~50 KB in flash)
OUTPUT_FILE = "frames.h"


class RegionSelector:
    def __init__(self):
        self.root = tk.Tk()
        self.root.attributes("-fullscreen", True)
        self.root.attributes("-alpha", 0.3)  # Semi-transparent overlay
        self.root.configure(bg="black")
        self.root.config(cursor="cross")
        self.root.attributes("-topmost", True)

        self.canvas = tk.Canvas(self.root, bg="black", highlightthickness=0)
        self.canvas.pack(fill=tk.BOTH, expand=True)

        self.label = tk.Label(
            self.root,
            text="Click and drag to frame the YouTube video • Release to start recording • Esc to cancel",
            bg="black",
            fg="white",
            font=("Arial", 13, "bold"),
        )
        self.label.place(relx=0.5, y=30, anchor="center")

        self.start_x = None
        self.start_y = None
        self.rect = None
        self.region = None

        self.canvas.bind("<ButtonPress-1>", self.on_press)
        self.canvas.bind("<B1-Motion>", self.on_drag)
        self.canvas.bind("<ButtonRelease-1>", self.on_release)
        self.root.bind("<Escape>", lambda e: self.root.destroy())

    def on_press(self, event):
        self.start_x = self.root.winfo_pointerx()
        self.start_y = self.root.winfo_pointery()
        if self.rect:
            self.canvas.delete(self.rect)
        self.rect = self.canvas.create_rectangle(
            event.x, event.y, event.x, event.y, outline="#00FF88", width=3
        )

    def on_drag(self, event):
        self.canvas.coords(self.rect, self.start_x, self.start_y, event.x, event.y)

    def on_release(self, event):
        end_x = self.root.winfo_pointerx()
        end_y = self.root.winfo_pointery()
        left = min(self.start_x, end_x)
        top = min(self.start_y, end_y)
        width = abs(end_x - self.start_x)
        height = abs(end_y - self.start_y)

        if width >= 20 and height >= 20:
            self.region = {
                "top": top,
                "left": left,
                "width": width,
                "height": height,
            }
        self.root.destroy()

    def get_region(self):
        self.root.mainloop()
        return self.region


def image_to_ssd1306_bytes(img: Image.Image) -> bytes:
    gray = img.convert("L")
    fitted = ImageOps.fit(
        gray, (WIDTH, HEIGHT), method=Image.Resampling.BILINEAR, centering=(0.5, 0.5)
    )
    bw = fitted.convert("1", dither=Image.Dither.FLOYDSTEINBERG)
    pixels = bw.load()

    buf = bytearray(WIDTH * HEIGHT // 8)
    for y in range(HEIGHT):
        for x in range(WIDTH):
            if pixels[x, y] != 0:
                buf[(y * WIDTH + x) // 8] |= 1 << (7 - (x % 8))
    return bytes(buf)


def main():
    print("Drag a green box around your YouTube video...")
    region = RegionSelector().get_region()
    if not region:
        print("Cancelled or box too small.")
        return

    print(
        f"Framed region: left={region['left']}, top={region['top']}, "
        f"width={region['width']}, height={region['height']}"
    )

    total_frames = FPS * DURATION_SEC
    frame_delay = 1.0 / FPS
    frames = []

    print("Starting recording in 2 seconds...")
    time.sleep(2)

    print(f"Recording {DURATION_SEC}s ({total_frames} frames) at {FPS} FPS...")
    with mss.mss() as sct:
        for i in range(total_frames):
            t0 = time.time()
            shot = sct.grab(region)
            img = Image.frombytes("RGB", shot.size, shot.bgra, "raw", "BGRX")
            frames.append(image_to_ssd1306_bytes(img))
            print(f"Captured frame {i + 1}/{total_frames}", end="\r")

            elapsed = time.time() - t0
            if elapsed < frame_delay:
                time.sleep(frame_delay - elapsed)

    print(f"\nWriting {OUTPUT_FILE}...")
    with open(OUTPUT_FILE, "w") as f:
        f.write("#pragma once\n#include <Arduino.h>\n\n")
        f.write(f"const int TOTAL_FRAMES = {total_frames};\n")
        f.write(f"const int FRAME_DELAY_MS = {int(frame_delay * 1000)};\n\n")
        f.write("const uint8_t PROGMEM videoFrames[][1024] = {\n")
        for idx, frame in enumerate(frames):
            hex_bytes = ", ".join(f"0x{b:02X}" for b in frame)
            comma = "," if idx < total_frames - 1 else ""
            f.write(f"  {{ {hex_bytes} }}{comma}\n")
        f.write("};\n")

    print(f"Done! Copy {OUTPUT_FILE} into your Arduino sketch folder.")


if __name__ == "__main__":
    main()