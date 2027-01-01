import ctypes
import time
import mss
import serial
from PIL import Image, ImageOps

COM_PORT = "COM11"  # Your ESP32_OLED Outgoing Bluetooth COM port
BAUD_RATE = 115200
WIDTH, HEIGHT = 128, 64


class POINT(ctypes.Structure):
    _fields_ = [("x", ctypes.c_long), ("y", ctypes.c_long)]


def get_mouse_pos():
    pt = POINT()
    ctypes.windll.user32.GetCursorPos(ctypes.byref(pt))
    return pt.x, pt.y


def select_video_region():
    print("Line up your YouTube video player:")
    input("1. Hover mouse at the TOP-LEFT corner of the video, then press Enter...")
    x1, y1 = get_mouse_pos()
    input("2. Hover mouse at the BOTTOM-RIGHT corner of the video, then press Enter...")
    x2, y2 = get_mouse_pos()

    left, top = min(x1, x2), min(y1, y2)
    width, height = abs(x2 - x1), abs(y2 - y1)
    if width < 10 or height < 10:
        raise ValueError("Selected region is too small. Run the script again.")

    print(f"Locked video region: left={left}, top={top}, width={width}, height={height}")
    return {"top": top, "left": left, "width": width, "height": height}


def image_to_ssd1306_bytes(img: Image.Image) -> bytes:
    # Crop-to-fill 128x64 (2:1) so the main video fills the OLED without stretching
    gray = img.convert("L")
    fitted = ImageOps.fit(
        gray,
        (WIDTH, HEIGHT),
        method=Image.Resampling.BILINEAR,
        centering=(0.5, 0.5),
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
    region = select_video_region()
    ser = serial.Serial(COM_PORT, BAUD_RATE, timeout=1)
    print(f"Streaming main video to {COM_PORT}... Press Ctrl+C to stop.")

    with mss.mss() as sct:
        while True:
            t0 = time.time()
            shot = sct.grab(region)
            img = Image.frombytes("RGB", shot.size, shot.bgra, "raw", "BGRX")
            frame = image_to_ssd1306_bytes(img)
            ser.write(b"\xAA\x55" + frame)

            # Cap at ~10 FPS so Bluetooth Serial stays smooth
            elapsed = time.time() - t0
            if elapsed < 0.1:
                time.sleep(0.1 - elapsed)


if __name__ == "__main__":
    main()