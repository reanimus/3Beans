-- The caller supplies two SD paths, a raw NAND CID and a distinct write marker.
emu:setPathOverride('sd', TESTDIR .. '/cid-sd-a.img')
emu:start()
local cpu = emu:getCPU('ARM9')
local bases = {0x10006000, 0x10007000}
local function park()
    for i, name in ipairs({'ARM9', 'ARM11A', 'ARM11B'}) do
        local c = emu:getCPU(name)
        local code = 0x20030000 + i * 0x100
        c:write32(code, name == 'ARM9' and 0xEE070F90 or 0xE320F003)
        c:writeRegister('cpsr', 0xD3); c:writeRegister('pc', code)
        assert(c:step() == 'step')
    end
    cpu:write32(0x10001000, 0)
    for _, base in ipairs(bases) do cpu:write32(base + 0x20, 0xFFFFFFFF) end
end
local function command(base, op, arg)
    cpu:write32(base + 0x1C, 0); cpu:write32(base + 4, arg or 0)
    cpu:write16(base, op)
    return cpu:read32(base + 0x1C) & 0x807F0001
end
local function response(base)
    local result = {}
    for i = 1, 4 do
        local address = base + 0xC + (i - 1) * 4
        result[i] = cpu:read32(address)
        assert(result[i] == cpu:read16(address) | (cpu:read16(address + 2) << 16))
    end
    return result
end
local function same(a, b)
    for i = 1, 4 do if a[i] ~= b[i] then return false end end
    return true
end
local function profile(raw)
    assert(raw[4] >> 24 == 0) -- TMIO exposes only CID[127:8].
    -- The independently maintained libn3ds TMIO getResponse reconstruction.
    local native = {
        ((raw[4] << 8) | (raw[3] >> 24)) & 0xFFFFFFFF,
        ((raw[3] << 8) | (raw[2] >> 24)) & 0xFFFFFFFF,
        ((raw[2] << 8) | (raw[1] >> 24)) & 0xFFFFFFFF,
        (raw[1] << 8) & 0xFFFFFFFF
    }
    local bytes = {}
    for _, word in ipairs(native) do
        for bit = 24, 0, -8 do bytes[#bytes + 1] = (word >> bit) & 0xFF end
    end
    assert(string.char(table.unpack(bytes, 1, 8)) == string.char(0xFF) .. '3B3BEAN')
    assert(bytes[9] == 0x10 and bytes[14] == 1 and bytes[15] == 0x71 and bytes[16] == 0)
    assert((((native[3] & 0xFFFFFF) << 8) | (native[4] >> 24)) ~= 0)
end
local identities = {}
for card, path in ipairs({'cid-sd-a.img', 'cid-sd-b.img'}) do
    if card > 1 then emu:setPathOverride('sd', TESTDIR .. '/' .. path); emu:reset() end
    park()
    for _, base in ipairs(bases) do
        cpu:write16(base + 2, 0)
        assert(command(base, 0) == 1)
        assert(command(base, 55) == 1 and command(base, 0x69, 0x40FF8000) == 1)
        assert(command(base, 13) == 1 and (cpu:read32(base + 0xC) >> 9) & 15 == 1)
        assert(command(base, 2) == 1)
        local cid = response(base); profile(cid)
        assert(not same(cid, NAND_CID))
        identities[card] = identities[card] or cid
        assert(same(cid, identities[card])) -- Both controllers share one card.
        assert(command(base, 13) == 1 and (cpu:read32(base + 0xC) >> 9) & 15 == 2)
        assert(command(base, 3) == 1 and command(base, 7, 0) == 1)
        assert(command(base, 0x60A, 1 << 16) == 1 and same(response(base), cid))
        assert(command(base, 13) == 1 and (cpu:read32(base + 0xC) >> 9) & 15 == 3)
        assert(command(base, 10, 1 << 16) == 1 and same(response(base), cid))
        for _, op in ipairs({2, 10}) do
            assert(command(base, 0x300 | op) == 1 and same(response(base), cid))
            assert(command(base, 0x400 | op) == 1 << 17 and same(response(base), cid))
            for controller, candidate in ipairs(bases) do
                if candidate == base then
                    for _, fault in ipairs({'crc', 'timeout'}) do
                        emu:injectSdFault(controller - 1, fault)
                        local flag = fault == 'crc' and 17 or 22
                        assert(command(base, 0x600 | op) == 1 << flag and same(response(base), cid))
                    end
                end
            end
            assert(command(base, 0x600 | op) == 1 and same(response(base), cid))
        end
        cpu:write16(base + 0xE0, 0); cpu:write16(base + 0xE0, 1)
        assert(command(base, 2) == 1 and same(response(base), cid))
        cpu:write16(base + 2, 1)
        for _, op in ipairs({2, 0x60A}) do
            assert(command(base, op) == 1 and same(response(base), NAND_CID))
        end
        cpu:write16(base + 2, 0)
    end
    emu:setSdCardState(false, false)
    for _, base in ipairs(bases) do
        local old = response(base)
        assert(command(base, 2) == 1 << 22 and same(response(base), old))
        cpu:write16(base + 2, 1)
        assert(command(base, 2) == 1 and same(response(base), NAND_CID))
        cpu:write16(base + 2, 0)
    end
    emu:setSdCardState(true, true)
    -- A raw data write, even with the advisory tab locked, must not change CID.
    local base = bases[1]
    assert(command(base, 16, 4) == 1)
    cpu:write16(base + 0xD8, 2); cpu:write16(base + 0x104, 4)
    cpu:write32(base + 0x10C, CID_WRITE_VALUE + card)
    assert(command(base, 24, 512) == 1 and emu:runFrame() == 'frame')
    for _, candidate in ipairs(bases) do
        assert(command(candidate, 2) == 1 and same(response(candidate), identities[card]))
    end
    emu:reset(); park()
    assert(command(base, 2) == 1 and same(response(base), identities[card]))
    emu:stop(); emu:start(); park()
    assert(command(base, 10) == 1 and same(response(base), identities[card]))
end
assert(not same(identities[1], identities[2])) -- Same contents/size, distinct configured media.
print(string.format('SD-CID-PASS %08X %08X %08X %08X', table.unpack(identities[1])))
