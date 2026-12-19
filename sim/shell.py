"""Run the real two-screen T3DS UI against local fixtures, or capture a walkthrough."""
import os
from pathlib import Path
import subprocess
import sys

from PIL import Image

ROOT = Path(__file__).resolve().parent
OUT = ROOT / "out"
SIZE = (400, 488)

class Shell:
    def __init__(self, interactive=False):
        if not (OUT / "font.bin").exists():
            raise SystemExit("Run python sim/font.py first")
        command = ["./t3ds"]
        if os.name == "nt":
            command = ["wsl", "--", "./t3ds"]
        if interactive:
            command.append("--gui")
        self.app = subprocess.Popen(command, cwd=OUT, stdin=subprocess.PIPE, stdout=subprocess.PIPE)

    def send(self, command):
        self.app.stdin.write((command + "\n").encode())
        self.app.stdin.flush()
        prefix = self.app.stdout.read(4)
        if prefix == b"ASK ":
            from tkinter import simpledialog
            hint = self.app.stdout.readline().decode().strip()
            initial = self.app.stdout.readline().decode().strip()
            response = simpledialog.askstring("T3DS · Offline", hint, initialvalue=initial)
            self.app.stdin.write(((response or "")[:500] + "\n").encode())
            self.app.stdin.flush()
            prefix = self.app.stdout.read(4)
        pixels = prefix + self.app.stdout.read(SIZE[0] * SIZE[1] * 3 - 4)
        if len(pixels) != SIZE[0] * SIZE[1] * 3:
            raise RuntimeError("The simulation stopped before a complete frame")
        self.image = Image.frombytes("RGB", SIZE, pixels)
        return self.image

    def close(self):
        self.app.stdin.close()
        if self.app.wait(timeout=10):
            raise RuntimeError("Simulation failed")

def walk(sim, steps):
    sim.send("start")
    for step in steps:
        if step.startswith("@"):
            target = OUT / (step[1:] + ".png")
            sim.image.save(target)
            print(target.name)
        else:
            sim.send(step)

def play(sim):
    import tkinter as tk
    from PIL import ImageTk
    root = tk.Tk()
    root.title("T3DS  /  Offline simulator")
    root.configure(bg="#111216")
    scale = 2 if root.winfo_screenheight() > 1070 else 1
    canvas = tk.Canvas(root, width=400*scale, height=488*scale, bd=0, highlightthickness=0)
    canvas.pack()
    item = canvas.create_image(0, 0, anchor="nw")
    def draw(cmd):
        image = sim.send(cmd)
        if scale > 1:
            image = image.resize((400*scale, 488*scale), Image.Resampling.NEAREST)
        canvas.frame = ImageTk.PhotoImage(image)
        canvas.itemconfig(item, image=canvas.frame)
    def stylus(event):
        x, y = event.x//scale-40, event.y//scale-248
        if 0 <= x < 320 and 0 <= y < 240:
            draw(f"hold {x} {y}")
    canvas.bind("<ButtonPress-1>", stylus)
    canvas.bind("<B1-Motion>", stylus)
    canvas.bind("<ButtonRelease-1>", lambda e: draw("release"))
    keys = dict(q="l", e="r", Return="a", Escape="b", Tab="select", w="cup", s="cdown",
                Prior="cleft", Next="cright", space="wait", f="zl", v="zr")
    def keyboard(event):
        key = keys.get(event.keysym, event.keysym.lower())
        if key in {"up","down","left","right","a","b","x","y","l","r","select","cup","cdown","cleft","cright","wait","zl","zr"}:
            draw(key)
        return "break"
    root.bind("<KeyPress>", keyboard)
    tk.Label(root, text="Q / E   tabs       Arrows   move       A / B   open / back       X / Y   actions\n"
        "W / S   scroll       PgUp / PgDn   page       Tab   settings",
        bg="#111216", fg="#d0d1d8", pady=6).pack()
    draw("start")
    root.mainloop()

if __name__ == "__main__":
    sim = Shell(interactive=len(sys.argv) == 1)
    try:
        if len(sys.argv)>1:
            walk(sim, sys.argv[1:])
        else:
            play(sim)
    finally:
        sim.close()
