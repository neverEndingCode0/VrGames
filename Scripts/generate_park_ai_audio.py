"""Bake mono park sounds offline with MOSS-SoundEffect v2.0 on Apple Silicon.

In a separate Python 3.12 environment, install mlx-lm and ftfy along with
https://github.com/xocialize/moss-soundeffect-mlx at 4e8e3e36d4d9c991d16a3e65a4b7099d406b9ed8.
Pass the local MLX model snapshot and the WAV directory used by Unreal's importer.
"""
import argparse
from pathlib import Path
import wave

import numpy as np
from moss_sfx_mlx.pipeline_mlx import MossSoundEffectPipeline


LOOPS = {
    "ParkAmbienceLoop": (
        1133,
        "Quiet landscaped outdoor amusement park from a pedestrian path on a warm afternoon. "
        "A continuous soft breeze moving through broadleaf trees, faint scattered bird calls "
        "blended into the distance, and a very low diffuse open-air background. Natural, even and calm, "
        "with no dominant foreground events.",
    ),
    "ParkRailLoop": (
        608,
        "Close low point of view from beneath a moving steel roller coaster car. "
        "Continuous rolling of polyurethane wheels against steel rail, fine rhythmic metal rattles "
        "and soft wind pressure at steady speed. Isolated dry sound, constant level.",
    ),
    "ParkLiftLoop": (
        728,
        "Continuous roller coaster chain lift pulling a log flume boat up a ramp. "
        "A steady repeated slow metallic chain and sprocket clatter with restrained machine rumble. "
        "Close field recording, no changes in speed.",
    ),
    "ParkWaterLoop": (
        341,
        "Close microphone beside a small fiberglass log flume boat coasting through a water channel. "
        "Continuous low swirling wake, fine irregular ripples and bubbles against the hull. "
        "Several seconds of steady motion with no big splashes, calm outdoor recording.",
    ),
    "ParkMotorLoop": (
        440,
        "Continuous muted drive noise from a compact fairground ride electric motor under load. "
        "Steady low mechanical whir with subtle gear chatter and soft rubber rolling noise. "
        "Close clean isolated dry recording, no changes in speed.",
    ),
    "ParkFountainLoop": (
        197,
        "A courtyard fountain with multiple small water jets steadily falling into a shallow stone pool. "
        "Small bright water droplets over continuous soft water wash, viewed a few meters away. "
        "Quiet outdoors, steady flow, no large splashes.",
    ),
    "ParkPirateSwingLoop": (
        492,
        "Close passenger perspective on a swinging wooden pirate ship amusement ride. "
        "Continuous gentle wind accompanied by low wooden hull creaks and soft metal linkage "
        "vibration underneath the floor. Steady textured movement, with no abrupt impacts.",
    ),
    "ParkPendulumSwingLoop": (
        587,
        "Close passenger perspective from a moving outdoor giant pendulum ride. "
        "Steady smooth wind rushing past a steel gondola with a faint deep bearing hum "
        "beneath it. Clean dry recording, even speed, no impacts or sharp whistles.",
    ),
    "ParkFerrisDriveLoop": (
        659,
        "Inside an enclosed observation wheel cabin, faint steady narrow-band electric gearbox "
        "hum conducted through the steel structure, with soft rollers and fine metal vibrations. "
        "A slow, smooth mechanism heard through a glass cabin floor, isolated and constant.",
    ),
    "ParkTowerWindLoop": (
        1294,
        "Steady broad gust from air rushing past the ears of a seated passenger on an open-air "
        "vertical amusement ride. Close airy midrange turbulence through the seat and restraint, "
        "soft low wind pressure, no whistles, screams or metal impacts. Isolated continuous sound.",
    ),
    "ParkCarouselDriveLoop": (
        1159,
        "From the wooden platform of a small traditional carousel moving slowly: a continuous "
        "low geared drive, faint even wheel rumble and subtle wooden floor resonance. Warm dry "
        "field recording, no music, organ, stops, clicks or voices.",
    ),
    "ParkChairChainLoop": (
        731,
        "From one suspended seat on a rotating wave swinger fairground ride, very close gentle "
        "small steel chain links shuffling against one another with a soft continuous outdoor breeze. "
        "Fine light metal texture, no large clanks, motor, music or voices. Steady movement.",
    ),
    "ParkBumperDriveLoop": (
        903,
        "A small indoor electric bumper car at steady speed, with a smooth low electric traction "
        "whine, faint rubber tyres on a polished steel floor and soft brush chatter. Close and dry, "
        "continuous sound without collisions, speed changes, music or voices.",
    ),
}

ONE_SHOTS = {
    "ParkSwing": (
        1247, 1.05,
        "One mechanical release at the base of a large swinging amusement ride. "
        "A damped steel pivot catch opens with a deep metallic clunk, followed by a short "
        "motor hum and a brief creak under load. Dry close recording with no bells or music.",
    ),
    "ParkCarousel": (
        1209, 1.25,
        "The drive of a traditional outdoor carousel engages once at walking pace. "
        "A quiet relay snap, a soft geared motor starting under load and one small wooden creak. "
        "Close, restrained machinery sound, no carousel music, organ or bells.",
    ),
    "ParkLatch": (
        941, .43,
        "Single close mechanical clack as a padded amusement ride lap bar ratchet locks. "
        "A compact weighted steel catch engages with a short rubber-damped tail. Dry isolated recording.",
    ),
    "ParkBrake": (
        362, 1.16,
        "One short rush of air and low friction as loaded amusement ride magnetic brakes engage. "
        "A soft controlled deceleration, brief textured hiss and low machinery tail. Close recording.",
    ),
    "ParkChain": (
        174, .72,
        "One amusement ride chain lift pickup: a steel pawl meeting a moving chain, two short "
        "closely spaced mechanical clacks, with a brief low gear vibration. Close dry recording.",
    ),

    "ParkConfirm": (
        815, .25,
        "One soft, short mechanical confirmation click from a real rubberized control panel. "
        "A single clean tactile snap, warm and subdued, followed by silence. No repeats.",
    ),
    "ParkRubberImpact": (
        289, .52,
        "A single low-speed bumper car collision, thick rubber bumpers compress with a dull "
        "solid thump followed by a short hollow fiberglass vibration. Close dry recording. One hit.",
    ),
    "ParkBoatSplash": (
        412, 1.55,
        "A small fiberglass flume boat hits a water trough. One sudden broad slapping splash "
        "followed by a brief heavy shower of droplets falling over its bow. Close passenger recording.",
    ),
    "ParkFerrisDoor": (
        344, 1.25,
        "Close cabin perspective on an observation wheel. A single pair of framed glass sliding doors "
        "glides shut on quiet rollers, then settles against a rubber stop with a light mechanical click. "
        "One continuous closing action. Muted, dry and intimate, no hiss or warning signal.",
    ),
    "ParkPirateGangwayStow": (
        3629, .95,
        "Single short movement of a steel boarding ramp sliding back on small steel rollers, "
        "a gritty mechanical roll that stops against a rubber end block. Close dry field recording, "
        "no motor whine, bell, sharp clang or other impacts.",
    ),
    "ParkPirateGangwayDeploy": (
        1774, 1.08,
        "A short steel boarding bridge gently rolls out toward a wooden boat deck. A soft metal "
        "slide and one low resonant landing clack against the threshold. Close dry recording, "
        "no voices or ringing metal.",
    ),
    "ParkSwingCollect": (
        2516, .48,
        "One soft bright glass chime from a single struck bell bead. A clean quick upward sheen "
        "with a short smooth decay. Gentle close game confirmation sound, no music, repeat or bass.",
    ),
    "ParkPirateBar": (
        972, .66,
        "One thick padded steel passenger lap bar locks into an old wooden amusement ride bench. "
        "Two closely spaced quiet ratchet teeth followed by a low spring catch and a brief wooden "
        "vibration. Very close muted field recording, one action, no other machinery.",
    ),
}


def write_loop(path, audio, sample_rate):
    # Blend the head into the tail, then start at the matching point in the head.
    overlap = sample_rate // 3
    audio = audio[sample_rate // 4 : -sample_rate // 4].copy()
    audio -= np.mean(audio)
    blend = np.linspace(0, 1, overlap, dtype=np.float32)
    audio[-overlap:] = audio[-overlap:] * (1 - blend) + audio[:overlap] * blend
    audio = audio[overlap:]
    write_pcm(path, audio, sample_rate, .16)


def write_one_shot(path, audio, sample_rate, duration):
    block = sample_rate // 100
    energy = np.square(audio[: len(audio) // block * block].reshape(-1, block)).mean(axis=1)
    onset = np.flatnonzero(energy >= energy.max() * .08)[0] * block if energy.max() > 0 else 0
    start = max(0, onset - 2 * block)
    clip = audio[start : start + int(sample_rate * duration)].copy()
    clip -= np.mean(clip)
    clip[:block] *= np.linspace(0, 1, block)
    tail = min(len(clip) // 2, int(sample_rate * min(duration * .22, .28)))
    clip[-tail:] *= np.linspace(1, 0, tail)
    write_pcm(path, clip, sample_rate, .19)


def write_pcm(path, audio, sample_rate, target_rms):
    rms = np.sqrt(np.mean(np.square(audio)))
    peak = np.max(np.abs(audio))
    if not np.isfinite(peak) or rms < 1e-5:
        raise ValueError(f"Inference returned silent or invalid audio for {path.name}")
    audio *= min(target_rms / rms, .85 / peak)
    with wave.open(str(path), "wb") as output:
        output.setparams((1, 2, sample_rate, 0, "NONE", "not compressed"))
        output.writeframes(np.rint(audio * 32767).astype("<i2").tobytes())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--only", choices=tuple(LOOPS) + tuple(ONE_SHOTS), nargs="+")
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    pipe = MossSoundEffectPipeline.from_pretrained(str(args.model.resolve()))
    print("MOSS-SoundEffect model loaded", flush=True)
    for name, (seed, prompt) in LOOPS.items():
        if args.only and name not in args.only:
            continue
        audio = pipe(prompt, seconds=7, num_inference_steps=65, cfg_scale=4.0, seed=seed,
                     negative_prompt="music, voices, screams, crowd, beeps, silence")
        write_loop(args.output / f"{name}.wav", np.array(audio[0, 0], dtype=np.float32), pipe.sample_rate)
        print(f"Generated {name}", flush=True)
    for name, (seed, duration, prompt) in ONE_SHOTS.items():
        if args.only and name not in args.only:
            continue
        audio = pipe(prompt, seconds=3, num_inference_steps=54, cfg_scale=4.0, seed=seed,
                     negative_prompt="music, voices, repeated sounds, beeps, distortion")
        write_one_shot(args.output / f"{name}.wav", np.array(audio[0, 0], dtype=np.float32),
                       pipe.sample_rate, duration)
        print(f"Generated {name}", flush=True)


if __name__ == "__main__":
    main()
