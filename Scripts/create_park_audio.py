"""Synthesize short mono Foley cues for the park. No recorded samples are required."""

import math
import random
import struct
import sys
import wave
from pathlib import Path


RATE = 32000


def transient(time, at, decay, attack=.005):
    elapsed = time - at
    if elapsed <= 0:
        return 0.0
    return min(1.0, elapsed / attack) * math.exp(-elapsed / decay)


def tone(time, frequency):
    return math.sin(math.tau * time * frequency)


def latch(time, low, grit):
    return (
        transient(time, .035, .038) * (.43 * grit + .25 * tone(time, 108))
        + transient(time, .109, .083) * (.25 * low + .33 * tone(time, 198) + .10 * tone(time, 638))
        + transient(time, .302, .046) * (.44 * grit + .18 * tone(time, 332))
    )


def chain(time, low, grit):
    phase = (time * (5.4 + time * .65)) % 1.0
    hit = transient(phase, 0, .142, .05)
    return hit * (.32 * grit + .20 * tone(time, 535)) + .19 * low + .10 * tone(time, 93 + time * 5)


def splash(time, low, grit):
    surge = transient(time, .02, .61, .09)
    wash = transient(time, .15, 1.32, .22)
    droplets = transient(time, .43, .19) + .7 * transient(time, .74, .22) + .50 * transient(time, 1.05, .23)
    return surge * (.90 * low + .53 * grit) + wash * (.48 * low + .18 * grit) + .26 * grit * droplets


def bumper(time, low, grit):
    return (
        transient(time, .019, .069) * (.68 * tone(time, 64) + .44 * low + .19 * grit)
        + transient(time, .062, .085) * (.46 * grit + .16 * tone(time, 246))
        + transient(time, .17, .038) * (.17 * grit + .19 * tone(time, 142))
    )


def carousel(time, low, grit):
    taper = min(1, time * 2.8)
    chatter = transient((time * 8.3) % 1.0, 0, .22, .085)
    speed = 56 + 16 * min(time, 1.3)
    return taper * (
        .23 * tone(time, speed) + .11 * tone(time, 2 * speed) + .15 * low + .12 * grit * chatter
    )


def swing(time, low, grit):
    ring = transient(time, .12, .38, .029)
    creak = tone(time, 138 - 39 * time) + .41 * tone(time, 303 - 43 * time)
    return ring * (.22 * creak + .35 * low) + transient(time, 0, .68, .21) * .31 * grit


def brake(time, low, grit):
    rush = transient(time, .02, .36, .055)
    return rush * (.51 * grit + .34 * low + .15 * tone(time, 105)) + .38 * latch(time * 1.14, low, grit)


CUES = (
    ("ParkLatch", .62, latch),
    ("ParkChain", 3.2, chain),
    ("ParkSplash", 2.45, splash),
    ("ParkBumper", .47, bumper),
    ("ParkCarousel", 3.4, carousel),
    ("ParkSwing", 1.3, swing),
    ("ParkBrake", 1.05, brake),
)


def write_cue(path, duration, mix, seed):
    rng = random.Random(seed)
    low = slow = 0.0
    samples = []
    for index in range(round(duration * RATE)):
        time = index / RATE
        noise = rng.uniform(-1.0, 1.0)
        low += .18 * (noise - low)
        slow += .027 * (noise - slow)
        grit = low - slow
        edge = min(1, time/.004, (duration-time)/.11)
        samples.append(math.tanh(mix(time, low, grit)) * edge)
    scale = .83 * 32767 / max(.01, max(abs(sample) for sample in samples))
    with wave.open(str(path), "wb") as output:
        output.setparams((1, 2, RATE, 0, "NONE", "not compressed"))
        output.writeframes(struct.pack(f"<{len(samples)}h", *(round(sample*scale) for sample in samples)))


def main():
    folder = Path(sys.argv[1])
    folder.mkdir(parents=True, exist_ok=True)
    for index, (name, duration, mix) in enumerate(CUES):
        write_cue(folder / f"{name}.wav", duration, mix, 1736 + index)


if __name__ == "__main__":
    main()
