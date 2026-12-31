"""Boot user-supplied firmware and check that it reaches a working screen.

The synthetic tests can't catch problems that only real software runs into, but dumps
can't be distributed. Provide your own with options or THREEBEANS_* variables; checks
without their files are skipped. Images are opened copy-on-write and never modified.
"""
import argparse
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib

ROOT = Path(__file__).resolve().parent.parent
WIDTH, HEIGHT = 400, 480
KEYS = {'A': 1 << 0, 'B': 1 << 1, 'START': 1 << 3, 'UP': 1 << 6, 'DOWN': 1 << 7}


class CheckFailed(Exception):
    pass


def decode_png(data):
    """Decode the emulator's 8-bit RGB(A) screenshots into rows of raw bytes."""
    assert data[:8] == b'\x89PNG\r\n\x1a\n', 'Not a PNG file'
    offset, packed, channels = 8, b'', 0
    while offset < len(data):
        length, kind = struct.unpack_from('>I4s', data, offset)
        chunk = data[offset + 8:offset + 8 + length]
        offset += length + 12
        if kind == b'IHDR':
            width, height, depth, color, _, _, interlace = struct.unpack('>IIBBBBB', chunk)
            assert (width, height, depth, interlace) == (WIDTH, HEIGHT, 8, 0) and color in (2, 6), 'Unexpected PNG format'
            channels = 3 if color == 2 else 4
        elif kind == b'IDAT':
            packed += chunk
    raw, stride = zlib.decompress(packed), WIDTH * channels
    rows, previous = [], bytearray(stride)
    for y in range(HEIGHT):
        start = y * (stride + 1)
        mode, row = raw[start], bytearray(raw[start + 1:start + 1 + stride])
        if mode == 2:
            row = bytearray((a + b) & 0xFF for a, b in zip(row, previous))
        elif mode:
            for i in range(stride):
                left = row[i - channels] if i >= channels else 0
                up, corner = previous[i], previous[i - channels] if i >= channels else 0
                if mode == 1:
                    predicted = left
                elif mode == 3:
                    predicted = (left + up) >> 1
                else:
                    a, b, c = abs(up - corner), abs(left - corner), abs(left + up - 2 * corner)
                    predicted = left if a <= b and a <= c else up if b <= c else corner
                row[i] = (row[i] + predicted) & 0xFF
        rows.append(bytes(row))
        previous = row
    return channels, rows


class Screens:
    """Colors on the top and bottom screens, leaving out the border beside the latter."""
    def __init__(self, data):
        channels, rows = decode_png(data)
        self.top = b''.join(rows[:240])
        self.bottom = b''.join(row[40 * channels:360 * channels] for row in rows[240:])
        self.colors = [len({part[i:i + 3] for i in range(0, len(part), channels)}) for part in (self.top, self.bottom)]

    def __eq__(self, other):
        return isinstance(other, Screens) and self.top == other.top and self.bottom == other.bottom


class Emulator:
    def __init__(self, args, name, extra):
        self.name, self.output = name, args.output
        self.deadline = time.monotonic() + args.timeout
        self.frame = 0
        self.log = open(args.output / (name + '.log'), 'wb')
        # An empty configuration keeps the results independent of saved settings
        config = args.output / (name + '-config')
        config.mkdir(exist_ok=True)
        if args.mcu_ram:
            shutil.copyfile(args.mcu_ram, config / 'mcu_ram.bin')
        if args.dsp_backend:
            # Settings without an option are given as saved ones, with the paths left at their defaults
            settings = {'dspBackend': args.dsp_backend}
            settings.update({name + 'Path': config / file for name, file in
                             (('boot11', 'boot11.bin'), ('boot9', 'boot9.bin'), ('nand', 'nand.bin'), ('sd', 'sd.img'))})
            (config / '3beans.ini').write_text(''.join(f'{name}={value}\n' for name, value in settings.items()))
        command = [str(args.binary), '--headless', '--copy-on-write', '--config-dir', str(config),
                   '--boot9', str(args.boot9), '--boot11', str(args.boot11), '--nand', str(args.nand),
                   '--script', str(ROOT / 'tests' / 'firmware_agent.lua'), *extra]
        if args.sd:
            command += ['--sd', str(args.sd)]
        if args.data_cache:
            command += ['--data-cache', args.data_cache]
        self.process = subprocess.Popen(command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=self.log)
        self.watchdog = threading.Timer(args.timeout, self.process.kill)
        self.watchdog.start()
        self.receive()

    def receive(self):
        for line in self.process.stdout:
            if line.startswith(b'@'):
                return line[1:].decode().strip()
            self.log.write(line)
        if time.monotonic() >= self.deadline:
            raise CheckFailed(f'timed out at frame {self.frame}; raise --timeout if it was still progressing')
        raise CheckFailed(f'emulator stopped at frame {self.frame}; see {self.name}.log')

    def send(self, *words):
        try:
            self.process.stdin.write('\t'.join(map(str, words)).encode() + b'\n')
            self.process.stdin.flush()
        except OSError:
            pass  # The reason is reported when receiving
        return self.receive()

    def run(self, frames):
        reason, frame = self.send('run', frames).split()
        self.frame = int(frame)
        if reason == 'poweroff':
            raise CheckFailed(f'guest powered off at frame {frame}')

    def screens(self, label=None):
        path = self.output / f'{self.name}-{label or "latest"}.png'
        self.send('shot', path)
        return Screens(path.read_bytes())

    def tap(self, x, y):
        self.send('press', x, y)
        self.run(10)
        self.send('release')
        self.run(30)

    def key(self, name):
        self.send('keys', KEYS[name])
        self.run(10)
        self.send('keys', 0)
        self.run(20)

    def wait(self, what, condition, frames, hold=1, step=30):
        """Run until a condition on the screens has held for a number of samples."""
        end, held = self.frame + frames, 0
        while self.frame < end:
            self.run(step)
            screens = self.screens()
            held = held + 1 if condition(screens) else 0
            if held >= hold:
                return screens
        raise CheckFailed(f'{what} by frame {self.frame} (colors {screens.colors}, {self.send("cpus")})')

    def close(self):
        # The agent returns when its input ends, which lets an instrumented build write its profile
        try:
            self.process.stdin.close()
            self.process.wait(timeout=30)
        except (OSError, subprocess.TimeoutExpired):
            self.process.kill()
            self.process.wait()
        self.watchdog.cancel()
        self.process.stdout.close()
        self.log.close()


def detailed(screens):
    # The HOME Menu and applications fill both screens, unlike boot and launch logos
    return min(screens.colors) >= 32


def check_nand(args):
    """Boot to the HOME Menu, then launch an application, which also restarts the DSP."""
    emulator = Emulator(args, 'nand', [])
    try:
        # Without its MCU RAM contents, Luma3DS first stops at a menu that START leaves
        last, unchanged = None, 0

        def ready(screens):
            nonlocal last, unchanged
            unchanged = unchanged + 1 if last == screens and max(screens.colors) > 1 else 0
            last = screens
            if unchanged == 10 and not detailed(screens):
                print(f'  nand: pressing START at an unchanging screen, frame {emulator.frame}', flush=True)
                emulator.screens('waiting')
                emulator.key('START')
            return detailed(screens)

        emulator.wait('HOME Menu did not appear', ready, args.frames, hold=4)
        emulator.screens('home')
        print(f'  nand: HOME Menu at frame {emulator.frame}', flush=True)

        # The menu ignores input while fading in, so repeat until it blanks the screens to launch
        for _ in range(8):
            emulator.tap(*args.launch)
            emulator.tap(160, 225)  # Open
            try:
                emulator.wait('', lambda screens: max(screens.colors) <= 4, 240, step=10)
                break
            except CheckFailed:
                if emulator.process.poll() is not None:
                    raise
        else:
            raise CheckFailed('nothing launched from the HOME Menu; check --launch')
        emulator.wait('launched software did not appear', detailed, args.frames, hold=4)
        emulator.screens('launched')
        return f'launched software at frame {emulator.frame}'
    finally:
        emulator.close()


def check_firm(args):
    """Boot a FIRM until it shows something that reacts to buttons."""
    emulator = Emulator(args, 'firm', ['--firm', str(args.firm)])
    try:
        end = emulator.frame + args.frames
        while emulator.frame < end:
            before = emulator.wait('nothing was displayed', lambda screens: max(screens.colors) > 1, args.frames)
            for key in ('DOWN', 'UP', 'B', 'A'):
                # Only count a change that follows the button, not an animation or a splash screen ending
                emulator.run(60)
                idle = emulator.screens()
                if idle != before:
                    before = idle
                    continue
                emulator.key(key)
                before = emulator.screens()
                if before != idle:
                    emulator.screens('ready')
                    return f'responded to {key} at frame {emulator.frame}'
        raise CheckFailed(f'no response to buttons by frame {emulator.frame} ({emulator.send("cpus")})')
    finally:
        emulator.close()


def main():
    def option(name, text, **kwargs):
        variable = 'THREEBEANS_' + name.upper().replace('-', '_')
        parser.add_argument('--' + name, type=Path, default=os.environ.get(variable) or None,
                            metavar='FILE', help=f'{text} (or {variable})', **kwargs)

    def point(text):
        x, y = map(int, text.split(','))
        if not (0 <= x < 320 and 0 <= y < 240):
            raise ValueError
        return x, y

    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('binary', type=Path, help='3beans executable')
    option('boot9', 'ARM9 boot ROM dump, required')
    option('boot11', 'ARM11 boot ROM dump, required')
    option('nand', 'NAND dump with GodMode9 essentials, required')
    option('sd', 'SD card image, needed if custom firmware loads from it')
    option('mcu-ram', "3Beans' mcu_ram.bin for the NAND, to boot as it last did")
    option('firm', 'FIRM to boot directly, such as GodMode9.firm')
    parser.add_argument('--skip-nand', action='store_true', help="don't boot the HOME Menu, only the FIRM")
    parser.add_argument('--data-cache', choices=('0', '1'),
                        help="3beans' --data-cache option, to check the model that ends with the boot ROM")
    parser.add_argument('--dsp-backend', choices=('0', '1'),
                        help='the saved DSP backend setting to use: 0 for the interpreter (default), 1 for HLE')
    parser.add_argument('--required', action='store_true', help='fail if the dumps are not provided')
    parser.add_argument('--launch', type=point, default=(34, 54), metavar='X,Y',
                        help='bottom screen position of an application on the HOME Menu, not one of the applets '
                             'along the top (default: the first slot, Health and Safety unless moved)')
    parser.add_argument('--frames', type=int, default=3000, help='emulated frames allowed for each step')
    parser.add_argument('--timeout', type=float, default=900, help='seconds allowed for each check')
    parser.add_argument('--output', type=Path, help='directory for screenshots and logs, kept afterwards')
    args = parser.parse_args()

    missing = [name for name in ('boot9', 'boot11', 'nand') if not getattr(args, name)]
    if missing:
        if args.required:
            parser.error('not provided: ' + ', '.join(missing))
        print('Firmware tests skipped; not provided: ' + ', '.join(missing))
        return 0
    for name in ('binary', 'boot9', 'boot11', 'nand', 'sd', 'mcu_ram', 'firm'):
        path = getattr(args, name)
        if path and not path.is_file():
            parser.error(f'{name} is not a file: {path}')
        if path:
            setattr(args, name, path.resolve())

    checks = {}
    if not args.skip_nand:
        checks['nand'] = check_nand
    if args.firm:
        checks['firm'] = check_firm
    if not checks:
        parser.error('--skip-nand leaves nothing to check without --firm')
    args.output = args.output.resolve() if args.output else Path(tempfile.mkdtemp(prefix='3beans-firmware-'))
    args.output.mkdir(parents=True, exist_ok=True)
    print(f'Firmware tests: {", ".join(checks)} (output in {args.output})', flush=True)

    # Each check has its own emulator, so they can run at the same time
    results = {}

    def run(name):
        started = time.monotonic()
        try:
            passed, text = True, checks[name](args)
        except CheckFailed as error:
            passed, text = False, str(error)
        except Exception as error:
            passed, text = False, f'{type(error).__name__}: {error}'
        results[name] = passed
        print(f'{"PASS" if passed else "FAIL"} {name}: {text} ({time.monotonic() - started:.0f}s)', flush=True)

    threads = [threading.Thread(target=run, args=(name,)) for name in checks]
    for thread in threads:
        thread.start()
    for thread in threads:
        thread.join()
    return 0 if all(results.values()) else 1


if __name__ == '__main__':
    sys.exit(main())
