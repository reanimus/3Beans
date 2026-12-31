#!/usr/bin/env python3
"""CLI integration tests: no console dumps, display, sound device, or third-party Python modules."""
from concurrent.futures import ThreadPoolExecutor
import json
import datetime
import re
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

binary = str(Path(sys.argv[1] if len(sys.argv) > 1 else './3beans').resolve())
source = Path(__file__).resolve().parent


def firm_image(sections, arm9=0x08000000, arm11=0x1FF80000, screens=True):
    header = bytearray(0x200)
    struct.pack_into('<4sIII', header, 0, b'FIRM', 0, arm11, arm9)
    header[0x10] = int(screens)
    payload = bytearray()
    for i, (address, data) in enumerate(sections):
        data = data + bytes((-len(data)) % 512)
        struct.pack_into('<IIII', header, 0x40 + i * 0x30, 0x200 + len(payload), address, len(data), 2)
        header[0x50 + i * 0x30:0x70 + i * 0x30] = hashlib.sha256(data).digest()
        payload += data
    return header + payload


def arm_code(*words):
    return struct.pack('<' + 'I' * len(words), *words)


def png_first_pixel(path):
    data = path.read_bytes()
    assert data[:8] == b'\x89PNG\r\n\x1a\n'
    offset, compressed = 8, b''
    while offset < len(data):
        size = struct.unpack('>I', data[offset:offset + 4])[0]
        kind, payload = data[offset + 4:offset + 8], data[offset + 8:offset + 8 + size]
        if kind == b'IHDR':
            assert struct.unpack('>IIBB', payload[:10]) == (400, 480, 8, 6)
        if kind == b'IDAT':
            compressed += payload
        offset += size + 12
    raw = zlib.decompress(compressed)
    # At the top-left all PNG filter predictors are zero.
    return raw[1:5]


def reported_config_dir(stderr):
    match = re.search(r'^Configuration directory: (.+)$', stderr, re.MULTILINE)
    assert match, stderr
    reported = Path(match.group(1))
    assert reported.is_absolute(), stderr
    return reported.resolve()


def run_native_tests(executable, root):
    """Run each hardware test in its own process, then the timing-sensitive host checks alone."""
    # Generous, as exhaustive instruction matrices take far longer on slow machines
    limit = 600
    started = time.monotonic()
    names = subprocess.run([executable, '--list'], check=True, capture_output=True, text=True).stdout.split()
    assert names, 'No native tests were listed'

    # Leave out the sparse multi-gigabyte images that the scripting tests create
    fixtures = [path for path in root.iterdir() if path.is_file() and path.stat().st_size <= 1 << 20]

    def run_test(name):
        begin = time.monotonic()
        with tempfile.TemporaryDirectory(prefix='3beans-native-') as directory:
            for path in fixtures:
                shutil.copy(path, directory)
            try:
                result = subprocess.run([executable, directory, name], cwd=directory, timeout=limit,
                                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True)
                output, passed = result.stdout, result.returncode == 0
                if not passed:
                    output += f'(exit code {result.returncode})'
            except subprocess.TimeoutExpired as error:
                # This is bytes even in text mode on some platforms
                output = error.stdout or ''
                output = output.decode(errors='replace') if isinstance(output, bytes) else output
                output, passed = output + f'\nTimed out after {limit} seconds', False
        return name, passed, output, time.monotonic() - begin

    # Each process can use several hundred megabytes, so don't scale to every core
    with ThreadPoolExecutor(max_workers=min(os.cpu_count() or 1, 4)) as pool:
        results = list(pool.map(run_test, names))
    for name, passed, output, _ in results:
        if output.strip():
            print(output.strip())
        if not passed:
            print(f'FAILED: {name}')
    slowest = sorted(results, key=lambda result: -result[3])[:5]
    print('Slowest native tests: ' + ', '.join(f'{name} {seconds:.1f}s' for name, _, _, seconds in slowest))
    failed = [name for name, passed, _, _ in results if not passed]
    assert not failed, 'Native tests failed: ' + ', '.join(failed)
    subprocess.run([executable, str(root), 'host'], cwd=root, check=True, timeout=limit)
    print(f'{len(names)} native session tests completed in {time.monotonic() - started:.2f}s', flush=True)

with tempfile.TemporaryDirectory(prefix='3beans-scripting-') as directory:
    root = Path(directory)
    directory = root.as_posix()
    for name in ('boot9.bin', 'boot11.bin'):
        (root / name).write_bytes(struct.pack('<I', 0xEAFFFFFE) * (0x10000 // 4))
    for index, name in ((1, 'override.img'), (2, 'second.img'), (3, 'saved.img'), (2, 'preflight.img')):
        (root / name).write_bytes(struct.pack('<H', index * 0x1111) + bytes(4094))
    (root / 'nand.bin').write_bytes(bytes(0x20000))
    # Both processors write a marker to shared RAM and park. No console code.
    arm9 = arm_code(0xE59F3008, 0xE3A04042, 0xE5834000, 0xEAFFFFFE, 0x20001000)
    arm11 = arm_code(0xE59F3008, 0xE3A04024, 0xE5834000, 0xEAFFFFFE, 0x20001004)
    firm = firm_image([(0x08000000, arm9), (0x1FF80000, arm11)])
    (root / 'homebrew.firm').write_bytes(firm)
    replacement = bytearray(arm9)
    struct.pack_into('<I', replacement, 4, 0xE3A04043)
    (root / 'replacement.firm').write_bytes(firm_image([(0x08000000, replacement), (0x1FF80000, arm11)]))
    (root / 'delayed.firm').write_bytes(firm_image([(0x08000000, arm9), (0x1FF80000, arm11)], arm11=0, screens=False))
    # Thumb entry on ARM9, shared FCRAM code, and a DSP WRAM ARM11 section.
    (root / 'thumb.firm').write_bytes(firm_image([(0x20002000, struct.pack('<HH', 0x2445, 0xE7FE)),
                                               (0x1FF00000, arm11)], arm9=0x20002001, arm11=0x1FF00000))
    # Separate ARM and Thumb core-1 entries write a shared marker and park.
    secondary = bytearray(0x12C)
    secondary[:len(arm11)] = arm11
    secondary[0x100:0x114] = arm_code(0xE59F3008, 0xE3A04061, 0xE5834000, 0xEAFFFFFE, 0x20001008)
    secondary[0x120:] = struct.pack('<HHHHI', 0x4B01, 0x2462, 0x601C, 0xE7FE, 0x20001008)
    (root / 'secondary.firm').write_bytes(firm_image([(0x08000000, arm9), (0x1FF80000, secondary)]))
    invalid = {'short': b'FIRM', 'hash': firm[:-1] + bytes([firm[-1] ^ 1])}
    # All structural checks use wide arithmetic and precede core replacement.
    for name, offset, value in [('magic', 0, 0), ('offset', 0x40, 0xFFFFFF00),
                                ('size', 0x48, 0xFFFFFF00), ('alignment', 0x44, 0x08000001),
                                ('mmio', 0x44, 0x10000000), ('wrap', 0x44, 0xFFFFFF00),
                                ('reserved', 0x74, 0x1FFFFC00), ('copy', 0x4C, 3),
                                ('entry', 12, 0x08000200), ('noarm9', 12, 0),
                                ('private', 8, 0x08000000), ('misaligned-entry', 12, 0x08000002),
                                ('overlap-file', 0x70, 0x200), ('overlap-ram', 0x74, 0x08000000),
                                ('framebuffers', 0x74, 0x18300000)]:
        bad = bytearray(firm)
        struct.pack_into('<I', bad, offset, value)
        invalid[name] = bad
    for name, data in invalid.items():
        (root / (name + '.firm')).write_bytes(data)
    ini = 'sdPath=saved.img\nboot9Path=missing9\nboot11Path=missing11\nnandPath=missingnand\ngpuRenderer=1\nthreadedGpu=1\nfpsLimiter=1\n'
    (root / '3beans.ini').write_text(ini)
    common = ['--headless', '--config-dir', directory, '--boot9', (root / 'boot9.bin').as_posix(),
              '--boot11', (root / 'boot11.bin').as_posix(), '--nand', (root / 'nand.bin').as_posix(), '--sd', (root / 'override.img').as_posix()]
    env = dict(os.environ, DISPLAY='', WAYLAND_DISPLAY='')

    # Build identity must work without initializing wx, boot assets or settings.
    for flags in (['--version'], ['--headless', '--version'],
                  ['--version', '--script', str(root / 'missing.lua'),
                   '--config-dir', str(root / 'version-config')]):
        result = subprocess.run([binary, *flags], cwd=root, env=env,
                                capture_output=True, text=True, timeout=10)
        assert result.returncode == 0 and result.stderr == '', result
        lines = result.stdout.splitlines()
        assert lines[0] == '3Beans' and len(lines) == 5, lines
        identity = dict(line.split(': ', 1) for line in lines[1:])
        assert re.fullmatch(r'[0-9a-f]{40}|[0-9a-f]{64}|unknown', identity['revision'])
        assert identity['state'] in ('clean', 'dirty', 'unknown')
        datetime.datetime.strptime(identity['date'], '%Y-%m-%dT%H:%M:%SZ')
        assert identity['date-kind'] in ('source-epoch', 'build-time')
        for variable, field in [('BUILD_REVISION', 'revision'), ('BUILD_DIRTY', 'state')]:
            if variable in os.environ:
                assert identity[field] == os.environ[variable], identity
        assert not (root / 'version-config').exists()
        assert (root / '3beans.ini').read_text() == ini


    def run(code, success=True, extra=(), timeout=30):
        script = root / 'test.lua'
        script.write_text('TESTDIR = ' + json.dumps(directory) + '\n' + code)
        result = subprocess.run([binary, *common, '--script', str(script), *extra], cwd=root,
                                env=env, capture_output=True, text=True, timeout=timeout)
        assert (result.returncode == 0) == success, (result.returncode, result.stdout, result.stderr)
        assert (root / '3beans.ini').read_text() == ini, 'Saved configuration changed'
        return result.stdout + result.stderr

    # Physical slot state is separate from backing-file write policy.
    before_card_state = (root / 'override.img').read_bytes()
    assert 'SD-CARD-STATE-API-PASS' in run((source / 'sd-card-state.lua').read_text(),
        extra=['--copy-on-write'])
    assert (root / 'override.img').read_bytes() == before_card_state
    absent = root / 'absent-card-config'
    absent.mkdir()
    (absent / '3beans.ini').write_text('sdPath=' + str(root / 'no-card.img') + '\n' +
        'boot9Path=' + str(root / 'boot9.bin') + '\nboot11Path=' + str(root / 'boot11.bin') +
        '\nnandPath=' + str(root / 'nand.bin') + '\ngpuRenderer=0\nthreadedGpu=0\nfpsLimiter=0\n')
    absent_script = root / 'absent-card.lua'
    absent_script.write_text("""
        emu:start()
        local c=emu:getCPU('ARM9')
        local state=emu:getSdCardState()
        assert(not state.inserted and not state.writeProtected)
        assert(c:read32(0x1000601C) & 0xA0 == 0)
        c:write32(0x10006004, 0x1AA); c:write16(0x10006000, 8)
        assert(c:read32(0x1000601C) & (1 << 22) ~= 0)
        assert(not pcall(function() emu:setSdCardState(true, true) end))
        assert(not emu:getSdCardState().inserted and not emu:getSdCardState().writeProtected)
    """)
    result = subprocess.run([binary, '--headless', '--copy-on-write', '--config-dir', str(absent),
        '--script', str(absent_script)], cwd=root, env=env, capture_output=True, text=True, timeout=10)
    assert result.returncode == 0, result.stdout + result.stderr

    # SD identity is independent of the NAND CID, model, write policy and data
    # changes. NAND response words must remain byte-exact for crypto consumers.
    cid_cards = [root / 'cid-sd-a.img', root / 'cid-sd-b.img']
    for card in cid_cards:
        card.write_bytes(bytes(4096))
    cid_signatures = []
    for model in (0, 2):
        for cow in (False, True):
            for variant in range(2):
                words = [0x12345678 ^ variant, 0x90ABCDEF, 0x55AA0102, 0x00A1B2C3 ^ variant]
                nand_bytes = bytearray(0x20000)
                struct.pack_into('<4I', nand_bytes, 0xC00, *words)
                nand = root / f'cid-nand-{variant}.bin'
                nand.write_bytes(nand_bytes)
                before = [card.read_bytes() for card in cid_cards]
                marker = 0xAC1D0000 + len(cid_signatures) * 2
                out = run('NAND_CID = {' + ','.join(map(str, words)) + '}\n' +
                          f'CID_WRITE_VALUE = {marker}\n' + (source / 'sd-cid.lua').read_text(),
                          extra=['--system-type', str(model), '--nand', str(nand)] +
                                (['--copy-on-write'] if cow else []))
                cid_signatures.append(re.search(r'SD-CID-PASS ([0-9A-F ]+)', out).group(1))
                assert nand.read_bytes() == nand_bytes
                for i, card in enumerate(cid_cards):
                    after = card.read_bytes()
                    if cow:
                        assert after == before[i]
                    else:
                        assert after[:512] == before[i][:512] and after[516:] == before[i][516:]
                        assert after[512:516] == struct.pack('<I', marker + i + 1)
    assert len(set(cid_signatures)) == 1
    # Resizing a virtual medium changes its synthetic identity.
    with cid_cards[0].open('r+b') as card:
        card.truncate(8192)
    out = run('emu:setPathOverride("sd", TESTDIR .. "/cid-sd-a.img"); emu:start(); '
              'local c=emu:getCPU("ARM9"); c:write16(0x10006000,2); '
              'print(string.format("SD-CID-PASS %08X %08X %08X %08X", '
              'c:read32(0x1000600C),c:read32(0x10006010),c:read32(0x10006014),c:read32(0x10006018)))')
    assert re.search(r'SD-CID-PASS ([0-9A-F ]+)', out).group(1) != cid_signatures[0]
    print('SD CID: 8 model/storage/NAND combinations and resized-media identity passed')

    # Classification uses loader/terminal state, never diagnostic text.
    classified = root / 'classified.lua'
    for code, flags, expected in [
            ('error("Script execution timed out")', [], 1),
            ('error("Cannot open missing.lua")', [], 1),
            ('this is invalid Lua', [], 1),
            ('while true do end', ['--timeout', '0.01'], 4),
            ('pcall(function() while true do end end)', ['--timeout', '0.01'], 4),
            ('local co = coroutine.create(function() while true do end end); coroutine.resume(co)',
             ['--timeout', '0.01'], 4),
            ("emu:clearPathOverride('boot9'); assert(not pcall(function() emu:start() end))", [], 0),
            ("emu:setPathOverride('sd', TESTDIR .. '/missing.img')", [], 6),
            ("emu:loadFirm(TESTDIR .. '/short.firm')", [], 7),
            ("local ok,e=pcall(function() emu:loadFirm(TESTDIR .. '/short.firm') end); "
             "assert(not ok and type(e)=='userdata' and tostring(e):find('Invalid homebrew FIRM')); error(e)", [], 7),
            ("local ok,e=pcall(function() emu:loadFirm(TESTDIR .. '/short.firm') end); error(tostring(e))", [], 1),
            ("assert(not pcall(function() emu:loadFirm(TESTDIR .. '/short.firm') end)); error('unrelated')", [], 1),
            ("local co=coroutine.create(function() emu:loadFirm(TESTDIR .. '/short.firm') end); "
             "local ok,e=coroutine.resume(co); assert(not ok); error(e)", [], 7),
            ("local ok,e=xpcall(function() emu:loadFirm(TESTDIR .. '/short.firm') end, function(e) return e end); "
             "assert(not ok); error(e)", [], 7),
            ("callbacks:add('start',function() emu:setPathOverride('sd',TESTDIR .. '/missing.img') end); emu:start()", [], 6),
            ("emu:start()", ['--boot9', str(root / 'absent-boot9')], 6),
            ("emu:start()", ['--boot9', str(root / 'override.img')], 7)]:
        classified.write_text('TESTDIR = ' + json.dumps(directory) + '\n' + code)
        result = subprocess.run([binary, *common, '--script', str(classified), *flags],
                                cwd=root, env=env, capture_output=True, text=True, timeout=10)
        assert result.returncode == expected, (expected, result)
    result = subprocess.run([binary, *common, '--script', str(root / 'absent-script.lua')],
                            cwd=root, env=env, capture_output=True, text=True, timeout=10)
    assert result.returncode == 3 and result.stdout == '', result

    # SD 2.00 CMD6 status is a 64-byte, MSB-first register delivered through
    # either little-endian TMIO FIFO. Check/set and invalid groups differ.
    run("""
        emu:start()
        local c = emu:getCPU('ARM9')
        for controller = 0, 1 do
            local b = 0x10006000 + controller * 0x1000
            local peer = 0x10006000 + (1 - controller) * 0x1000
            c:write32(b + 0x20, 0xFFFFFFFF)
            c:write32(peer + 0x20, 0xFFFFFFFF)
            local function cmd(command, arg)
                c:write32(b + 0x1C, 0)
                c:write32(b + 4, arg or 0)
                c:write16(b, command)
                return c:read32(b + 0x0C)
            end
            local function speed(base)
                c:write16(base, 9)
                local word = c:read32(base + 0x14)
                assert((word >> 12) & (1 << 10) ~= 0) -- CSD class 10
                return word >> 24
            end
            for _, wide in ipairs({false, true}) do
                cmd(0); cmd(7, 0x10000)
                c:write16(b + 0xD8, wide and 2 or 0)
                local function data(count)
                    local bytes = {}
                    for i = 0, count - 1, (wide and 4 or 2) do
                        local word = wide and c:read32(b + 0x10C) or c:read16(b + 0x30)
                        for j = 0, (wide and 3 or 1) do bytes[i+j] = (word >> (8*j)) & 255 end
                    end
                    assert(c:read32(b + 0x1C) & 4 ~= 0)
                    return bytes
                end
                local function switch(arg)
                    c:write16(b + 0x26, 64); c:write16(b + 0x104, 64)
                    assert(cmd(6, arg) & (1 << 22) == 0)
                    assert(c:read32(b + 0x1C) & 5 == 1) -- response, no data-end yet
                    local bytes = data(64)
                    assert(bytes[12] == 0 and bytes[13] == 3) -- default/high speed support
                    assert(bytes[17] == 1) -- structure version
                    for i = 18, 63 do assert(bytes[i] == 0) end -- ready, reserved
                    return bytes
                end
                assert(speed(b) == 0x32)
                local status = switch(0x00FFFFF1) -- check high speed
                assert(status[0] == 0 and status[1] == 100 and status[16] == 1)
                assert(speed(b) == 0x32) -- check has no side effect
                assert(switch(0x80FFFFF1)[16] == 1)
                assert(speed(b) == 0x5A and speed(peer) == 0x5A)
                assert(switch(0x00FFFFFF)[16] == 1) -- no change reports selected
                assert(switch(0x00FFFFF0)[16] == 0) -- query default, keep high speed
                assert(speed(b) == 0x5A)
                status = switch(0x80FFFFF2) -- unsupported group-1 function
                assert(status[1] == 0 and status[16] & 15 == 15 and speed(b) == 0x5A)
                status = switch(0x80FFFF10) -- group 2 invalid: must not change group 1
                assert(status[1] == 0 and status[16] >> 4 == 15 and speed(b) == 0x5A)
                for group = 2, 5 do
                    local arg = (0x80FFFFF0 & ~(15 << (group * 4))) | (1 << (group * 4))
                    status = switch(arg)
                    assert(status[1] == 0 and speed(b) == 0x5A)
                end
                emu:injectSdFault(controller, 'crc')
                cmd(6, 0x80FFFFF0)
                assert(c:read32(b + 0x1C) & (1 << 17) ~= 0)
                assert(speed(b) == 0x5A) -- failed command never switches
                c:write16(b + 0xE0, 0); c:write16(b + 0xE0, 1)
                assert(speed(b) == 0x5A) -- controller reset isn't a card reset
                assert(switch(0x80FFFFF0)[16] == 0 and speed(b) == 0x32)
                switch(0x80FFFFF1)
                cmd(0)
                assert(speed(b) == 0x32 and speed(peer) == 0x32)
                assert(cmd(6, 0x80FFFFF1) & (1 << 22) ~= 0) -- idle state
                cmd(7, 0x10000)
                assert(cmd(6, 0x81FFFFF1) & (1 << 22) ~= 0) -- reserved argument
                c:write16(b + 2, 1)
                assert(cmd(6, 0x80FFFFF1) & (1 << 22) ~= 0) -- legacy MMC, not SD
                c:write16(b + 2, 0)
                c:write16(b + 0x26, 8); c:write16(b + 0x104, 8)
                c:write16(b + 2, 1)
                cmd(55); cmd(0x73)
                local mmcScr = data(8)
                for i = 0, 7 do assert(mmcScr[i] == 0) end -- legacy NAND must not advertise SD2 SWITCH_FUNC
                c:write16(b + 2, 0)
                cmd(55); cmd(0x73)
                local scr = data(8)
                assert(scr[0] == 2 and scr[1] == 5) -- SD 2.00, 1/4-bit bus
                for i = 2, 7 do assert(scr[i] == 0) end
            end
        end
    """)

    # Controller-local reset/abort must cancel queued I/O, including writes.
    run("""
        emu:start()
        local c = emu:getCPU('ARM9')
        for controller = 0, 1 do
            local b = 0x10006000 + controller * 0x1000
            c:write32(b + 0x20, 0xFFFFFFFF)
            assert(c:read16(b + 0xE0) == 7)
            c:write16(b + 0x24, 0xFFFF)
            assert(c:read16(b + 0x24) == 0x7FF)
            c:write8(b + 0x24, 0x20)
            assert(c:read16(b + 0x24) == 0x720)
            c:write16(b + 0x28, 0xFFFF)
            assert(c:read16(b + 0x28) == 0xC1FF)
            c:write16(b + 8, 0xFFFF)
            assert(c:read16(b + 8) == 0x101)
            for _, wide in ipairs({false, true}) do
                c:write16(b + 0xD8, wide and 2 or 0)
                c:write16(b + 0x26, 512)
                c:write16(b + 0x104, 512)
                local function fill()
                    for n = 1, (wide and 128 or 256) do
                        if wide then c:write32(b + 0x10C, 0x12345678)
                        else c:write16(b + 0x30, 0x1234) end
                    end
                end
                local function readfirst()
                    return wide and c:read32(b + 0x10C) or c:read16(b + 0x30)
                end
                for _, stop in ipairs({'command', 'register', 'reset'}) do
                    c:write32(b + 4, 0)
                    c:write16(b, 24)
                    fill() -- queued write, no scheduler advancement yet
                    if stop == 'reset' then
                        c:write16(b + 0xE0, 0)
                        assert(c:read16(b + 0xE0) == 6)
                        assert(c:read16(b + 0x28) == 0x40EE)
                        assert(c:read16(b + 0x24) & 0x500 == 0)
                        assert(c:read16(b + 8) == 0)
                        assert(c:read32(b + 0x0C) == 0)
                        assert(c:read32(b + 0x2C) == 0x2000)
                        c:write16(b + 0x24, 0xFFFF)
                        c:write16(b + 0x28, 0)
                        c:write16(b + 8, 0x101)
                        c:write16(b, 8)
                        assert(c:read32(b + 0x0C) == 0)
                        assert(c:read32(b + 0x1C) == 0xA0)
                        assert(c:read16(b + 0x24) == 0x2FF)
                        assert(c:read16(b + 0x28) == 0x40EE)
                        assert(c:read16(b + 8) == 0)
                        assert(c:read16(b + 0x30) == 0)
                        c:step()
                        c:write16(b + 0xE0, 0xFFFF)
                    elseif stop == 'register' then
                        c:write16(b + 8, 1)
                    else
                        c:write16(b, 12)
                        assert(c:read32(b + 0x0C) & 0x1E00 == 4 << 9)
                    end
                    c:write32(b + 0x1C, 0)
                    c:step()
                    assert(c:read32(b + 0x1C) & 4 == 0)
                    c:write16(b, 17)
                    c:step()
                    assert(readfirst() == 0x1111) -- aborted write never persisted
                    -- Abort with unread data: draining it cannot complete a transfer.
                    c:write16(b, 12)
                    c:write32(b + 0x1C, 0)
                    for n = 2, (wide and 128 or 256) do readfirst() end
                    c:step()
                    assert(c:read32(b + 0x1C) & 4 == 0)
                    if wide then assert(c:read16(b + 0x100) & 0x300 == 0) end
                    -- A queued read must also be canceled before release/retry.
                    c:write16(b, 17)
                    c:write16(b + 0xE0, 0)
                    c:write16(b + 0xE0, 1)
                    c:step()
                    assert(c:read32(b + 0x1C) == 0xA0)
                    c:write16(b, 17)
                    c:step()
                    assert(readfirst() == 0x1111)
                end
                -- Prefill after an aborted read must discard read data, then
                -- preserve host data when the write command is issued.
                c:write16(b, 12)
                fill()
                c:write32(b + 4, 512)
                c:write16(b, 24)
                c:step()
                c:write16(b, 17)
                c:step()
                assert(readfirst() == (wide and 0x12345678 or 0x1234))
                c:write16(b, 12)
            end
            emu:injectSdFault(controller, 'timeout')
            c:write16(b + 0xE0, 0)
            c:write16(b + 0xE0, 1)
            c:write16(b, 13)
            assert(c:read32(b + 0x1C) & (1 << 22) ~= 0)
        end
    """, extra=['--copy-on-write'])

    run("""
        emu:start()
        local c = emu:getCPU('ARM9')
        local all = 0xFFFFFFFF
        local function base(i) return 0x10006000 + i * 0x1000 end
        local function cmd(i, command, argument)
            c:write32(base(i) + 0x1C, 0) -- W0C, clear previous completion/errors
            c:write32(base(i) + 4, argument or 0)
            c:write16(base(i), command)
            return c:read32(base(i) + 0x1C), c:read32(base(i) + 0x2C)
        end
        assert(not pcall(function() emu:injectSdFault(2, 'crc') end))
        assert(not pcall(function() emu:injectSdFault(0, 'invalid') end))
        for controller = 0, 1 do
            for _, kind in ipairs({'crc', 'timeout'}) do
                local irq = kind == 'crc' and (1 << 17) or (1 << 22)
                local detail = kind == 'crc' and (1 << 8) or (1 << 16)
                local armirq = 1 << (16 + controller * 2)
                c:write32(base(controller) + 0x20, all) -- mask all controller interrupts
                cmd(controller, 0x408, 0x1AA)
                c:write32(0x10001004, all)
                emu:injectSdFault(controller, kind)
                assert(not pcall(function() emu:injectSdFault(controller, kind) end))
                -- Another controller must not consume the injected error.
                local other_status = cmd(1-controller, 0x408, 0x1AA)
                assert(other_status & 1 ~= 0)
                local status, errors = cmd(controller, 0x408, 0x155)
                assert(status & 0x807F0005 == irq)
                assert(errors == 0x2000 | detail)
                assert(c:read32(base(controller) + 0xC) == 0x1AA)
                assert(c:read32(0x10001004) & armirq == 0)
                c:write32(base(controller) + 0x20, all ~ irq)
                assert(c:read32(0x10001004) & armirq ~= 0)
                c:write32(base(controller) + 0x1C, all ~ irq)
                assert(c:read32(base(controller) + 0x1C) & irq == 0)
                assert(c:read32(base(controller) + 0x2C) == 0x2000 | detail)
                status, errors = cmd(controller, 0x408, 0x155)
                assert(status & 0x807F0001 == 1 and errors == 0x2000)
                assert(c:read32(base(controller) + 0xC) == 0x155)

                -- Failed read/write commands must not start a data transfer.
                for _, command in ipairs({17, 24}) do
                    emu:injectSdFault(controller, kind)
                    status = cmd(controller, command, 0)
                    assert(status & 0x03000005 == 0)
                    emu:runFrame()
                    assert(c:read32(base(controller) + 0x1C) & 0x03000005 == 0)
                end
                c:write16(base(controller) + 0x26, 512)
                status = cmd(controller, 17, 0)
                emu:runFrame()
                assert(c:read16(base(controller) + 0x30) == 0x1111)
                for i = 2, 256 do c:read16(base(controller) + 0x30) end
            end
        end
        -- No-response commands don't consume faults; R3 doesn't consume CRC faults.
        emu:injectSdFault(0, 'timeout')
        assert(cmd(0, 0x300) & 1 ~= 0)
        assert(cmd(0, 13) & (1 << 22) ~= 0)
        cmd(0, 55)
        emu:injectSdFault(0, 'crc')
        assert(cmd(0, 0x769, 0x40FF8000) & 1 ~= 0)
        assert(cmd(0, 13) & (1 << 17) ~= 0)
        emu:injectSdFault(0, 'timeout'); emu:injectSdFault(0, 'none')
        assert(cmd(0, 13) & 1 ~= 0)

        -- Explicit response selection and independently generated mismatch errors.
        cmd(0, 0x408, 0x1AA)
        assert(cmd(0, 0x308, 0x155) & 1 ~= 0)
        assert(c:read32(base(0) + 0xC) == 0x1AA) -- no response stored
        assert(cmd(0, 0x400) & (1 << 22) ~= 0) -- CMD0 cannot supply R1
        assert(cmd(0, 0x60D) & (1 << 17) ~= 0) -- CMD13 cannot supply R2
        assert(cmd(0, 0x409) & (1 << 17) ~= 0) -- CMD9 supplies R2
        for _, invalid in ipairs({0x10D, 0x20D, 0xB00, 0x8D}) do
            assert(cmd(0, invalid) & (1 << 31) ~= 0)
        end
        assert(cmd(0, 0x800) & 1 ~= 0) -- Auto ignores explicit data bits for CMD0
        emu:injectSdFault(0, 'crc')
        emu:reset()
        assert(cmd(0, 13) & 0x807F0001 == 1)
    """)

    csd_helpers = """
        local cpu = emu:getCPU('ARM9')
        function command(controller, number, argument)
            local base = 0x10006000 + controller * 0x1000
            cpu:write32(base + 4, argument or 0)
            cpu:write16(base, number)
            return cpu:read32(base + 0xC)
        end
        function acmd41(argument)
            command(0, 55)
            return command(0, 0x40 + 41, argument)
        end
        function capacity(port)
            cpu:write16(0x10006002, port)
            command(0, 9)
            -- Reconstruct a native CSD just as TMIO drivers do.
            local response = {}
            for i = 0, 3 do response[i] = cpu:read32(0x1000600C + i * 4) end
            local csd = {}
            for i = 0, 3 do
                csd[i] = ((response[i] << 8) | (i > 0 and response[i-1] >> 24 or 0)) & 0xFFFFFFFF
            end
            local function field(bit, width)
                local value = 0
                for i = 0, width - 1 do
                    value = value | (((csd[(bit+i)//32] >> ((bit+i)%32)) & 1) << i)
                end
                return value
            end
            assert(field(84, 12) & 0x15 == 0x15) -- basic, read, write
            assert(field(12, 2) == 0) -- not write-protected
            local structure = field(126, 2)
            if structure == 1 then
                assert(field(80, 4) == 9)
                return (field(48, 22) + 1) << 19, true
            end
            assert(structure == 0 and field(80, 4) >= 9)
            return (field(62, 12) + 1) << (field(47, 3) + 2 + field(80, 4)), false
        end
        function read_marker(controller, address)
            local base = 0x10006000 + controller * 0x1000
            cpu:write16(base + 2, 0)
            cpu:write16(base + 0x26, 512)
            command(controller, 17, address)
            assert(emu:runFrame() == 'frame')
            local first = cpu:read16(base + 0x30)
            for i = 2, 256 do cpu:read16(base + 0x30) end
            return first
        end
    """
    sizes = [(4096, 4096), (5000, 4096), (16 << 20, 16 << 20)]
    # Avoid allocating multi-GB fixtures on platforms without POSIX sparse-file semantics.
    if os.name != 'nt':
        sizes += [(1 << 30, 1 << 30), (2 << 30, 2 << 30), (3 << 30, 3 << 30),
                  ((5 << 30) + 123, 5 << 30)]
    for size, reported in sizes:
        card = root / 'csd-card.img'
        with card.open('wb') as f:
            f.truncate(size)
            f.seek(512)
            f.write(struct.pack('<H', 0xC0DE))
        high = size > (2 << 30)
        run(csd_helpers + f"""
            emu:start()
            local bytes, hc = capacity(0)
            assert(bytes == {reported} and hc == {str(high).lower()})
            local nand_bytes, nand_hc = capacity(1)
            assert(nand_bytes == 0x20000 and not nand_hc)
            emu:getCPU('ARM9'):write16(0x10006002, 0)
            command(0, 0)
            assert(acmd41(0) & 0xC0000000 == 0)
            assert(acmd41(0x00FF8000) & 0xC0000000 == {0 if high else 0x80000000})
            assert(acmd41(0x40FF8000) & 0xC0000000 == {0xC0000000 if high else 0x80000000})
            assert(read_marker(1, {1 if high else 512}) == 0xC0DE)
            for controller = 0, 1 do
                local b = 0x10006000 + controller * 0x1000
                emu:getCPU('ARM9'):write16(b + 0xE0, 0)
                emu:getCPU('ARM9'):write16(b + 0xE0, 1)
            end
            assert(read_marker(1, {1 if high else 512}) == 0xC0DE)
            local rca = command(0, 3) >> 16
            assert(rca == 1)
            command(0, 7, rca << 16)
            assert(command(0, 13) & 0x1F00 == 0x900)
            command(0, 55); command(0, 0x46, 2)
            command(0, 55); command(0, 0x6A, 0)
            command(1, 55); command(1, 0) -- CMD0 must cancel APP_CMD too.
            assert(read_marker(0, 512) == 0xC0DE)
            assert(read_marker(0, 1) == 0)
        """, extra=['--sd', str(card), '--copy-on-write'])
        card.unlink()

    # Strict register diagnostics fail even when Lua catches the host exception.
    unknown_helpers = """
        function unknown_op(cpu, opcode)
            cpu:write32(0x20030000, opcode)
            cpu:writeRegister('cpsr', 0xD3)
            cpu:writeRegister('r0', 0x12345678)
            cpu:writeRegister('r1', 0x10145FFC)
            cpu:writeRegister('pc', 0x20030000)
            cpu:step()
        end
    """
    for cpu in ('ARM9', 'ARM11A', 'ARM11B', 'ARM11C', 'ARM11D'):
        for operation, space, address, width, direction, value in [
                ("c:read8(0x10145FFC)", 'MMIO', '10145FFC', 1, 'read', '00000000'),
                ("c:write16(0x10145FFC, 0xABCD)", 'MMIO', '10145FFC', 2, 'write', '0000ABCD'),
                ("c:write32(0x10145FFC, 0x12345678)", 'MMIO', '10145FFC', 4, 'write', '12345678'),
                ("unknown_op(c, 0xEE1F0F10)", 'CP15', '000F0000', 4, 'read', '00000000'),
                ("unknown_op(c, 0xEE0F0F10)", 'CP15', '000F0000', 4, 'write', '12345678')]:
            setup = "emu:start(); local c = emu:getCPU('" + cpu + "'); "
            if cpu in ('ARM11C', 'ARM11D'):
                setup += "emu.physical:write8(" + hex(0x10141310 + (2 if cpu == 'ARM11C' else 3)) + ", 1); "
            result = run(unknown_helpers + setup + "pcall(function() " + operation + " end)",
                         False, extra=['--trap-unknown-registers', '--system-type', '2'])
            for field in ('space=' + space, 'cpu=' + cpu, 'address=0x' + address, 'width=' + str(width),
                          'direction=' + direction, 'value=0x' + value):
                assert field in result, (field, result)
    # Guest loads/stores and instruction stepping use the same diagnostics.
    for opcode in ('0xE5910000', '0xE5810000'):
        result = run(unknown_helpers + "emu:start(); unknown_op(emu:getCPU('ARM9'), " + opcode + ")",
                     False, extra=['--trap-unknown-registers'])
        assert 'space=MMIO' in result and 'width=4' in result
    # Policy survives reset and stop/start; known accesses remain usable.
    for lifecycle in ('emu:reset()', 'emu:stop(); emu:start()'):
        result = run("emu:start(); " + lifecycle + """
            local c = emu:getCPU('ARM9')
            assert(c:read8(0x10010010) >= 0)
            c:write8(0x10144000, 0x4A); c:write8(0x10144001, 0x82)
            c:write8(0x10144000, 0x7E); c:write8(0x10144001, 0x80)
            c:write8(0x10144000, 0x55); c:write8(0x10144001, 0x81)
        """, False, extra=['--trap-unknown-registers'])
        assert 'space=I2C' in result and 'address=0x014A007E' in result and 'value=0x00000055' in result
    run(unknown_helpers + """
        emu:start()
        local c = emu:getCPU('ARM9')
        assert(c:read32(0x10005FFC) == 0)
        c:write32(0x10005FFC, 0x12345678)
        unknown_op(c, 0xEE1F0F10)
        assert(c:readRegister('r0') == 0)
    """)

    for bus, device, register, read, expected_space, expected_address in [
            (1, 0x4A, 0x7E, True, 'I2C', '014A007E'),
            (0, 0x78, 0x1234, False, 'I2C', '00780034'),
            (2, 0x50, 0, False, 'I2C-device', '02500000')]:
        # The existing camera address parser retains an 8-bit register address.
        base = (0x10161000, 0x10144000, 0x10148000)[bus]
        operations = [(device, 0x82)]
        if device == 0x78:
            operations += [(register >> 8, 0x80)]
        operations += [(register & 255, 0x80)]
        if read:
            operations += [(device | 1, 0x82)]
        else:
            operations += [(0xAB, 0x81)]
        code = "emu:start(); local c = emu:getCPU('ARM11A'); "
        for data, control in operations:
            code += f"c:write8({base}, {data}); c:write8({base + 1}, {control}); "
        if read:
            code += f"c:write8({base + 1}, 0xA1)"
        result = run(code, False, extra=['--trap-unknown-registers'])
        assert 'space=' + expected_space in result and 'address=0x' + expected_address in result, result
        assert 'cpu=ARM11A' in result, result

    result = run("emu:start(); emu:getCPU('ARM11A'):read32(0x17E003FC)", False,
                 extra=['--trap-unknown-registers'])
    assert 'cpu=ARM11A' in result and 'address=0x17E003FC' in result, result

    # A guest ARM driver must see non-secure managers reject secure DMAGO,
    # recover through DMAKILL, and copy through channel 1 using DMAGO ns.
    assert 'DMA-SECURITY-GUEST-PASS' in run((source / 'dma-security.lua').read_text(),
        extra=['--trap-unknown-registers', '--copy-on-write'])

    # Native SD card errors, byte-exact short blocks and capacity enforcement.
    # All storage is synthetic, and both overlay and persistent paths are checked.
    block_script = (source / 'sd-blocks.lua').read_text()
    block_sd, block_nand = root / 'sd-blocks.img', root / 'sd-blocks-nand.bin'
    block_initial = bytes((i * 37 + 11) & 255 for i in range(5000))
    block_sd.write_bytes(block_initial)
    block_nand.write_bytes(bytes(0x20000))
    block_flags = ['--sd', str(block_sd), '--nand', str(block_nand)]
    assert 'SD-BLOCKS-PASS' in run('SD_CAPACITY=4096\n' + block_script,
        extra=[*block_flags, '--copy-on-write'], timeout=60)
    assert block_sd.read_bytes() == block_initial
    assert block_nand.read_bytes() == bytes(0x20000)
    assert 'SD-BLOCKS-PASS' in run('SD_CAPACITY=4096\n' + block_script, extra=block_flags, timeout=60)
    assert block_sd.stat().st_size == 5000 and block_sd.read_bytes()[4096:] == block_initial[4096:]
    assert block_nand.stat().st_size == 0x20000
    if os.name != 'nt':
        with block_sd.open('wb') as f:
            f.truncate((3 << 30) + 123)
        # Negotiated SDHC uses sectors on both controllers; the partial tail
        # beyond the advertised CSD capacity is not addressable.
        assert 'SD-BLOCKS-PASS' in run('HIGH_CAPACITY=true; SD_CAPACITY=3<<30\n' + block_script,
            extra=[*block_flags, '--copy-on-write'], timeout=30)
        assert block_sd.stat().st_size == (3 << 30) + 123

    # COW opens base images read-only and shares writes across controllers/resets.
    storage_helpers = """
        local cpu = emu:getCPU('ARM9')
        function block(controller, port, address, value)
            local base = 0x10006000 + controller * 0x1000
            cpu:write16(base + 2, port)
            cpu:write32(base + 4, 8)
            cpu:write16(base, 16)
            cpu:write16(base + 0x26, 8)
            cpu:write32(base + 4, address)
            cpu:write16(base, value and 24 or 17)
            if value then
                for i = 0, 3 do cpu:write16(base + 0x30, value + i) end
            end
            assert(emu:runFrame() == 'frame')
            if not value then
                local words = {}
                for i = 1, 4 do words[i] = cpu:read16(base + 0x30) end
                return words
            end
        end
        function mcu(reg, value)
            local function send(data, ctl)
                cpu:write8(0x10144000, data); cpu:write8(0x10144001, ctl)
            end
            send(0x4A, 0x82); send(reg, 0x80)
            if value then send(value, 0x81); return end
            send(0x4B, 0x82)
            cpu:write8(0x10144001, 0xA1)
            return cpu:read8(0x10144000)
        end
        function verify_storage()
            for port = 0, 1 do
                local words = block(1 - port, port, 504)
                for i = 1, 4 do assert(words[i] == 0xA000 + port * 0x100 + i - 1) end
                assert(block(port, port, 520)[1] == 0)
            end
            mcu(0x60, 1); assert(mcu(0x61) == 0xA5)
        end
        function change_storage()
            for port = 0, 1 do block(port, port, 504, 0xA000 + port * 0x100) end
            mcu(0x60, 1); mcu(0x61, 0xA5)
        end
    """
    originals = {name: (root / name).read_bytes() for name in ('override.img', 'nand.bin')}
    mcu_path = root / 'mcu_ram.bin'
    for existing_mcu in (False, True):
        if existing_mcu:
            mcu_path.write_bytes(bytes([0x5A]) * 200)
        try:
            if os.name != 'nt':
                for name in originals:
                    (root / name).chmod(0o444)
                if existing_mcu:
                    mcu_path.chmod(0o444)
            run(storage_helpers + """
                emu:start(); change_storage(); verify_storage()
                emu:reset(); verify_storage()
                emu:stop(); emu:start(); verify_storage()
                emu:stop()
            """, extra=['--copy-on-write'])
            run(storage_helpers + "emu:start(); change_storage(); error('storage cleanup test')",
                False, extra=['--copy-on-write'])
            for name, content in originals.items():
                assert (root / name).read_bytes() == content, 'COW changed ' + name
            if existing_mcu:
                assert mcu_path.read_bytes() == bytes([0x5A]) * 200
            else:
                assert not mcu_path.exists(), 'COW created MCU state on disk'
            # A separate process does not inherit the discarded overlays.
            run(storage_helpers + """
                emu:start()
                for port = 0, 1 do assert(block(port, port, 504)[1] == 0) end
            """, extra=['--copy-on-write'])
        finally:
            for name in originals:
                (root / name).chmod(0o644)
            if mcu_path.exists():
                mcu_path.chmod(0o644)
                mcu_path.unlink()
    # Persistent mode still writes storage normally, using dedicated test copies.
    (root / 'writable.img').write_bytes(originals['override.img'])
    (root / 'writable-nand.bin').write_bytes(originals['nand.bin'])
    run(storage_helpers + "emu:start(); change_storage(); emu:stop()",
        extra=['--sd', str(root / 'writable.img'), '--nand', str(root / 'writable-nand.bin')])
    assert (root / 'writable.img').read_bytes()[504:512] == struct.pack('<4H', *range(0xA000, 0xA004))
    assert (root / 'writable-nand.bin').read_bytes()[504:512] == struct.pack('<4H', *range(0xA100, 0xA104))
    assert mcu_path.read_bytes()[1] == 0xA5
    mcu_path.unlink()

    # Exercise the real CLI-to-core path, including policy persistence on reset.
    trap_script = """
        local function check_policy()
            for _, name in ipairs({'ARM9', 'ARM11A'}) do
                local cpu = emu:getCPU(name)
                cpu:write32(0x20030000, 0xEE200E10) -- Unexecuted CP14 trace write: diagnostic on ARM11, UND on ARM9
                cpu:writeRegister('cpsr', 0xD3)
                cpu:writeRegister('pc', 0x20030000)
                assert(cpu:step() == 'step')
                assert((cpu:readRegister('cpsr') & 31 == 27) == EXPECT[name])
            end
        end
        emu:start(); check_policy()
        emu:reset(); check_policy()
        emu:stop(); emu:start(); check_policy()
    """
    for options, arm9, arm11 in [([], True, True),
            (['--skip-unhandled-instructions', 'ARM9'], True, True),
            (['--skip-unhandled-instructions', 'arm11'], True, False),
            (['--skip-unhandled-instructions', ' Arm9, ARM11,arm9 '], True, False),
            (['--skip-unhandled-instructions', 'ARM9', '--skip-unhandled-instructions', 'ARM11'], True, False),
            (['--skip-unhandled-instructions', 'ARM9,ARM11', '--trap-unhandled-instructions', 'ARM9'], True, False),
            (['--trap-unhandled-instructions', 'ARM9,ARM11', '--skip-unhandled-instructions', 'ARM11'], True, False)]:
        run('EXPECT = {ARM9 = ' + str(arm9).lower() + ', ARM11A = ' + str(arm11).lower() + '}\n' + trap_script,
            extra=options)
    for option in ('--trap-unhandled-instructions', '--skip-unhandled-instructions'):
        for value in ('', ' ', ',', 'ARM9,', ',ARM11', 'ARM9,,ARM11', 'ARM11A', 'ARM11B', 'DSP', 'ARM 9'):
            result = subprocess.run([binary, option, value], capture_output=True, text=True)
            assert result.returncode == 2 and option in result.stderr, result
        result = subprocess.run([binary, option], capture_output=True, text=True)
        assert result.returncode == 2 and 'Missing value' in result.stderr, result
    run("""
        emu:start()
        for _, name in ipairs({'ARM9', 'ARM11A'}) do
            local cpu = emu:getCPU(name)
            for _, opcode in ipairs({0xE7F000F0, 0xDE00}) do
                cpu:write32(0x20030000, opcode)
                cpu:writeRegister('cpsr', opcode == 0xDE00 and 0xF3 or 0xD3)
                cpu:writeRegister('pc', 0x20030000)
                assert(cpu:step() == 'step')
                assert(cpu:readRegister('cpsr') & 31 == 27)
                assert(cpu:readRegister('lr') == 0x20030000 + (opcode == 0xDE00 and 2 or 4))
            end
        end
    """, extra=['--skip-unhandled-instructions', 'ARM9,ARM11'])

    # Explicit zero overrides nonzero saved settings; resets keep the override.
    original_ini = ini
    ini += 'systemType=2\nunitType=3\n'
    (root / '3beans.ini').write_text(ini)
    model_script = """
        local function check_model()
            assert(emu:getCPU('ARM9'):read8(0x10010010) == UNIT)
            assert(emu:getCPU('ARM11A'):read16(0x10140FFC) == SOC)
        end
        emu:start(); check_model()
        emu:reset(); check_model()
        emu:stop(); emu:start(); check_model()
    """
    for system in range(3):
        for unit in range(4):
            run('UNIT = %d; SOC = %d\n' % (unit, 7 if system == 2 else 1) + model_script,
                extra=['--system-type', str(system), '--unit-type', str(unit)])
    run('UNIT = 3; SOC = 7\n' + model_script) # another process still inherits the saved model
    run('UNIT = 3; SOC = 7\n' + model_script, extra=['--data-cache', '0', '--data-cache', '1'])
    run('UNIT = 0; SOC = 1\n' + model_script,
        extra=['--system-type', '2', '--system-type', '1', '--unit-type', '3', '--unit-type', '0'])
    for option, invalid in [('--system-type', ('3', '-1', '', 'old', '1.0', '01', ' 1')),
                            ('--unit-type', ('4', '-1', '', 'retail', '1.0', '01', ' 1')),
                            ('--data-cache', ('2', '-1', '', 'fast', '1.0', '01', ' 1'))]:
        for value in invalid:
            result = subprocess.run([binary, option, value], capture_output=True, text=True)
            assert result.returncode == 2 and option in result.stderr, result
        result = subprocess.run([binary, option], capture_output=True, text=True)
        assert result.returncode == 2 and 'Missing value' in result.stderr, result
    ini = original_ini
    (root / '3beans.ini').write_text(ini)

    assert 'integration passed' in run((source / 'integration.lua').read_text(), timeout=60)
    assert png_first_pixel(root / 'red.png') == bytes((255, 0, 0, 255))
    assert png_first_pixel(root / 'green.png') == bytes((0, 255, 0, 255))
    storage_before = [(root / name).read_bytes() for name in ('override.img', 'nand.bin')]
    for model in (1, 2): # Old and New 3DS handoffs, independent of NAND detection.
        model_dir = root / ('model-' + str(model))
        model_dir.mkdir()
        model_ini = ini + 'systemType=' + str(model) + '\n'
        (model_dir / '3beans.ini').write_text(model_ini)
        (root / 'homebrew.firm').write_bytes(firm) # The reset test replaces this file.
        assert 'FIRM tests passed' in run((source / 'firm.lua').read_text(),
                                        extra=['--firm', (root / 'homebrew.firm').as_posix(),
                                               '--config-dir', str(model_dir)], timeout=60)
        assert (model_dir / '3beans.ini').read_text() == model_ini, 'Model configuration changed'
    assert png_first_pixel(root / 'firm-ui.png') == bytes((255, 0, 0, 255))
    assert storage_before == [(root / name).read_bytes() for name in ('override.img', 'nand.bin')]
    # Keep diagnostics off stdout so scripts can emit machine-readable output.
    script = root / 'streams.lua'
    script.write_text("print('result-data'); console:warn('warning-data'); console:error('logged-error'); error('uncaught-error')")
    result = subprocess.run([binary, *common, '--script', str(script)], cwd=root,
                            capture_output=True, text=True, timeout=30)
    assert result.returncode == 1 and result.stdout == 'result-data\n', result
    for message in ('warning-data', 'logged-error', 'uncaught-error', 'stack traceback'):
        assert message in result.stderr, result
    assert reported_config_dir(result.stderr) == root.resolve(), result
    assert (root / '3beans.ini').read_text() == ini

    # Discovery: local ini, explicit directory over local ini, then platform default.
    script.write_text("print('discovery-ok')")
    empty_cwd = root / 'empty-cwd'
    empty_cwd.mkdir()
    fake_home = root / 'fake-home'
    discovery_env = dict(env, HOME=str(fake_home), APPDATA=str(fake_home), XDG_CONFIG_HOME=str(fake_home))
    platform_dir = fake_home / ('3Beans' if sys.platform == 'win32' else
                               'Library/Application Support/3Beans' if sys.platform == 'darwin' else '3beans')
    for cwd, args, expected, defaults in [
            (root, [], root, False),
            (root, ['--config-dir', str(empty_cwd)], empty_cwd, True),
            (empty_cwd, [], platform_dir, True)]:
        result = subprocess.run([binary, '--headless', '--script', str(script), *args],
                                cwd=cwd, env=discovery_env, capture_output=True, text=True, timeout=30)
        assert result.returncode == 0 and result.stdout == 'discovery-ok\n', result
        assert reported_config_dir(result.stderr) == expected.resolve(), result
        assert ('using defaults' in result.stderr) == defaults, result
    assert not (empty_cwd / '3beans.ini').exists() and not platform_dir.exists()

    power_helpers = """
        local cpu = emu:getCPU('ARM9')
        function request_power(value)
            local function send(data, control)
                cpu:write8(0x10144000, data)
                cpu:write8(0x10144001, control)
            end
            send(0x4A, 0x82); send(0x20, 0x80); send(value, 0x81)
        end
    """
    run(power_helpers + """
        local off, reboot = 0, 0
        callbacks:add('poweroff', function()
            off = off + 1
            assert(emu:getPowerRequest() & 1 ~= 0)
            assert(not pcall(function() emu:reset() end))
        end)
        callbacks:add('reboot', function()
            reboot = reboot + 1
            assert(emu:getPowerRequest() & 6 ~= 0)
        end)
        emu:start()
        for _, value in ipairs({1, 2, 4, 7}) do
            assert(emu:getPowerRequest() == 0)
            request_power(0)
            assert(emu:getPowerRequest() == 0)
            request_power(value)
            assert(emu:getPowerRequest() == value)
            local reason = value & 1 ~= 0 and 'poweroff' or 'reboot'
            assert(emu:runFrame() == reason)
            local cycle = emu:currentCycle()
            assert(emu:currentCycle() == cycle and emu:getPowerRequest() == value)
            if reason == 'poweroff' then
                assert(emu:getCPU('ARM9'):step() == reason)
                assert(emu:runFrame() == reason)
                assert(emu:currentCycle() == cycle)
                assert(not pcall(function() emu:resume() end))
            else
                -- The next advance re-enters boot and execution carries on.
                assert(emu:runFrame() == 'frame')
                assert(emu:currentCycle() > cycle and emu:getPowerRequest() == 0)
            end
            emu:reset()
        end
        assert(off == 2 and reboot == 2)
        emu:stop(); emu:start()
        assert(emu:getPowerRequest() == 0)
    """)
    assert 'power callback failed' in run(power_helpers + """
        emu:start()
        callbacks:add('poweroff', function() error('power callback failed') end)
        request_power(1)
        pcall(function() emu:runFrame() end)
    """, False)

    assert 'deliberate failure' in run("error('deliberate failure')", False)
    assert 'stack traceback' in run("local function f() error('trace') end; f()", False)
    assert 'frame failed' in run("emu:start(); callbacks:add('frame', function() error('frame failed') end); emu:runFrame()", False)
    run('this is not Lua', False)
    run('while true do end', False, ['--timeout', '0.1'], timeout=5)
    run('while true do pcall(function() while true do end end) end', False, ['--timeout', '0.1'], timeout=5)
    run('pcall(function() while true do end end)', False, ['--timeout', '0.1'], timeout=5)
    run("emu:start(); callbacks:add('frame', function() while true do pcall(function() while true do end end) end end); emu:runFrame()", False, ['--timeout', '0.1'], timeout=5)
    run('emu:start(); while true do emu:runFrame() end', False, ['--timeout', '0.3'], timeout=5)
    run("emu:setPathOverride('boot9', TESTDIR .. '/override.img')", False)
    # A pure script never implicitly boots, and multiple script files share globals.
    first, second = root / 'first.lua', root / 'second.lua'
    first.write_text('shared = 123')
    second.write_text('assert(shared == 123); assert(next(emu:getPaths().mounted) == nil)')
    result = subprocess.run([binary, '--headless', '--config-dir', str(root / 'no-settings'),
                             '--script', str(first), '--script', str(second)], capture_output=True, text=True)
    assert result.returncode == 0, result.stdout + result.stderr
    assert not (root / 'no-settings').exists(), 'Headless startup wrote default settings'
    # Global package mutation cannot panic the host when the next file loads.
    for mutation in ('package = nil', 'package.path = nil', 'package.path = 42',
                     'package = setmetatable({}, {__index = function() error("metatable") end})'):
        first.write_text(mutation)
        second.write_text('assert(1 + 1 == 2)')
        result = subprocess.run([binary, '--headless', '--script', str(first), '--script', str(second)],
                                cwd=root, capture_output=True, text=True, timeout=5)
        assert result.returncode == 0, (mutation, result.stdout, result.stderr)
    if len(sys.argv) > 2:
        run_native_tests(str(Path(sys.argv[2]).resolve()), root)
        assert png_first_pixel(root / 'desktop-latest.png') == bytes((255, 0, 0, 255))
    for args in (['--headless'], ['--unknown'], ['--script'], ['--timeout', 'nan']):
        assert subprocess.run([binary, *args], capture_output=True).returncode == 2
print('CLI scripting tests passed')
