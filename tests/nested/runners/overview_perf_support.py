import os
import statistics
import threading
import time
from pathlib import Path

FRAME_MS = 1000.0 / 60.0
SAMPLE_S = 0.1


COUNTER_CLIENT = """import QtQuick
import QtQuick.Window

Window {
    readonly property var args: Qt.application.arguments
    readonly property string label: args[args.length - 1]

    width: 400
    height: 300
    visible: true
    title: label
    color: "#2f3033"

    Rectangle {
        width: 80
        height: 80
        anchors.centerIn: parent
        color: "#1b91d5"

        RotationAnimation on rotation {
            from: 0
            to: 360
            duration: 1000
            loops: Animation.Infinite
        }
    }

    FrameAnimation {
        running: true
        onTriggered: console.log("F|" + label)
    }
}
"""



class FrameLog:
    def __init__(self):
        self.stamps = {}
        self.lock = threading.Lock()

    def attach(self, stream):
        threading.Thread(target=self.read, args=(stream,), daemon=True).start()

    def read(self, stream):
        for raw in stream:
            now = time.monotonic()
            line = raw.decode(errors="replace").strip()
            if "F|" in line:
                with self.lock:
                    self.stamps.setdefault(line.split("F|", 1)[1], []).append(now)

    def between(self, label, start, end):
        with self.lock:
            return [stamp for stamp in self.stamps.get(label, []) if start <= stamp < end]


class CpuSampler:
    def __init__(self, pid):
        self.pid = pid
        self.samples = []
        self.running = threading.Event()
        self.thread = threading.Thread(target=self.loop, daemon=True)

    def read(self):
        main = int(Path(f"/proc/{self.pid}/task/{self.pid}/schedstat").read_text().split()[0])
        total = sum(int(Path(task, "schedstat").read_text().split()[0]) for task in Path(f"/proc/{self.pid}/task").iterdir())
        return time.monotonic(), main, total

    def loop(self):
        while not self.running.is_set():
            self.samples.append(self.read())
            self.running.wait(SAMPLE_S)

    def start(self):
        self.thread.start()

    def stop(self):
        self.running.set()
        self.thread.join()

    def between(self, start, end):
        return [sample for sample in self.samples if start <= sample[0] <= end]



def process_cpu_seconds(process):
    fields = Path(f"/proc/{process.pid}/stat").read_text().rsplit(")", 1)[1].split()
    return (int(fields[11]) + int(fields[12])) / os.sysconf("SC_CLK_TCK")


def kwin_pid():
    pid = os.getpid()
    while pid > 1:
        text = Path(f"/proc/{pid}/stat").read_text()
        if text[text.index("(") + 1 : text.rindex(")")] == "kwin_wayland":
            return pid
        pid = int(text.rsplit(")", 1)[1].split()[1])
    raise RuntimeError("the nested kwin_wayland is not an ancestor of this runner")


def percentile(values, fraction):
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(fraction * len(ordered)))] if ordered else float("nan")


def analyse(stamps, samples):
    first, last = samples[0], samples[-1]
    seconds = last[0] - first[0]
    frames = [stamp for stamp in stamps if first[0] <= stamp < last[0]]
    per_frame = []
    for earlier, later in zip(samples, samples[1:]):
        count = sum(1 for stamp in frames if earlier[0] <= stamp < later[0])
        if count:
            per_frame.append((later[1] - earlier[1]) / 1e6 / count)
    intervals = [(b - a) * 1000.0 for a, b in zip(frames, frames[1:])]
    return {
        "seconds": seconds,
        "frames": len(frames),
        "fps": len(frames) / seconds,
        "main_ms_per_frame": (last[1] - first[1]) / 1e6 / max(len(frames), 1),
        "main_p95": percentile(per_frame, 0.95),
        "main_max": max(per_frame, default=float("nan")),
        "all_ms_per_frame": (last[2] - first[2]) / 1e6 / max(len(frames), 1),
        "main_percent": (last[1] - first[1]) / 1e9 / seconds * 100.0,
        "interval_p50": statistics.median(intervals) if intervals else float("nan"),
        "interval_p95": percentile(intervals, 0.95),
        "interval_max": max(intervals, default=float("nan")),
        "late": sum(1 for value in intervals if value > FRAME_MS * 1.5),
    }
