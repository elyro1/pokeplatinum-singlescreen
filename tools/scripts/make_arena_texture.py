#!/usr/bin/env python3
"""Turn a painted ground image into a detail texture for the HD battle arenas.

    make_arena_texture.py <painting.png> <res/bwbattle/arena/name.jpg> [--size 1024] [--flatten 0.7]

The game tiles these textures over an arena's ground (src/port/battle_arena.c) and adds each texel's difference
from the texture's mean color to the ground's own color. So the image is made to repeat without a seam, and its
large light and dark patches, which would show the repeat from afar, are evened out. Needs Pillow; the build only
embeds the finished JPEGs.
"""
import argparse

from PIL import Image, ImageChops, ImageFilter, ImageStat


def wrapped_blur(image, radius):
    """A Gaussian blur that wraps around the image's edges."""
    width, height = image.size
    tiled = Image.new(image.mode, (width * 3, height * 3))
    for y in range(3):
        for x in range(3):
            tiled.paste(image, (x * width, y * height))
    return tiled.filter(ImageFilter.GaussianBlur(radius)).crop((width, height, width * 2, height * 2))


def make_seamless(image):
    """Near its edges the image gives way to itself shifted by half its size, whose edges are its middle."""
    width, height = image.size

    def ramp(size):
        values = []
        for i in range(size):
            t = min(max((min(i, size - 1 - i) / (size / 2) - 0.06) / (0.36 - 0.06), 0), 1)
            values.append(round(255 * t * t * (3 - 2 * t)))
        return bytes(values)

    across = Image.frombytes('L', (width, 1), ramp(width)).resize((width, height))
    down = Image.frombytes('L', (1, height), ramp(height)).resize((width, height))
    return Image.composite(image, ImageChops.offset(image, width // 2, height // 2), ImageChops.darker(across, down))


def flatten(image, amount):
    """Evens out patches broader than an eighth of the image, as a factor around each channel's mean."""
    broad = wrapped_blur(image, image.width / 8)
    means = ImageStat.Stat(image).mean
    bands = []
    for band, broad_band, mean in zip(image.split(), broad.split(), means):
        factors = [1 - amount + amount * mean / max(value, 1) for value in range(256)]
        values = bytes(min(255, round(texel * factors[patch]))
            for texel, patch in zip(band.tobytes(), broad_band.tobytes()))
        bands.append(Image.frombytes('L', image.size, values))
    return Image.merge('RGB', bands)


def main():
    parser = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    parser.add_argument('source')
    parser.add_argument('output')
    parser.add_argument('--size', type=int, default=1024)
    parser.add_argument('--flatten', type=float, default=0.7, help='how much of the large patches to even out')
    parser.add_argument('--quality', type=int, default=88)
    args = parser.parse_args()

    image = Image.open(args.source).convert('RGB').resize((args.size, args.size), Image.LANCZOS)
    image = flatten(make_seamless(image), args.flatten)
    image.save(args.output, quality=args.quality, subsampling=0)


if __name__ == '__main__':
    main()
