-- Native 3DS SD slot inputs; all writes run under --copy-on-write.
assert(not pcall(function() emu:getSdCardState() end))
assert(not pcall(function() emu:setSdCardState(false, false) end))
emu:start()
local cpu = emu:getCPU('ARM9')
local bases = {0x10006000, 0x10007000}
local function park()
    for i, name in ipairs({'ARM9', 'ARM11A', 'ARM11B'}) do
        local c = emu:getCPU(name)
        local address = 0x20030000 + i * 0x100
        c:write32(address, name == 'ARM9' and 0xEE070F90 or 0xE320F003)
        c:writeRegister('cpsr', 0xD3)
        c:writeRegister('pc', address)
        assert(c:step() == 'step')
    end
    cpu:write32(0x10001000, 0)
end
local function status(base) return cpu:read32(base + 0x1C) end
local function command(base, op, arg)
    cpu:write32(base + 0x1C, 0)
    cpu:write32(base + 4, arg or 0)
    cpu:write16(base, op)
end
park()
local state = emu:getSdCardState()
assert(state.inserted and not state.writeProtected)
state.inserted = false
assert(emu:getSdCardState().inserted)
for _, args in ipairs({{}, {false}, {0, false}, {true, 0}, {'yes', false}, {false, 'no'}}) do
    assert(not pcall(function() emu:setSdCardState(table.unpack(args)) end))
end
for _, base in ipairs(bases) do
    cpu:write32(base + 0x20, 0xFFFFFFFF)
    cpu:write32(base + 0x1C, 0)
    cpu:write16(base + 0x28, 0x40EF) -- 256 HCLK qualification delay.
    assert(status(base) == 0xA0)
end
emu:setSdCardState(false, true)
for _, base in ipairs(bases) do
    assert(status(base) == 8) -- Removal edge; both external switch inputs low.
    assert(cpu:read32(base + 0xF8) == 4) -- eMMC remains inserted.
    cpu:write32(base + 0x1C, 0)
    command(base, 8, 0x1AA)
    assert(status(base) & ((1 << 22) | 1) == 1 << 22)
    assert(cpu:read32(base + 0x2C) == 0x12000)
end
emu:setSdCardState(true, true)
assert(emu:getSdCardState().inserted and emu:getSdCardState().writeProtected)
for _, base in ipairs(bases) do
    cpu:write32(base + 0x1C, 0)
    assert(status(base) == 0) -- Connected, locked, not yet qualified.
end
assert(emu:runFrame() == 'frame')
for _, base in ipairs(bases) do
    assert(status(base) == 0x30)
    cpu:write32(base + 0x1C, 0)
    assert(status(base) == 0x20)
    cpu:write16(base + 0xE0, 0)
    assert(status(base) == 0x20)
    cpu:write16(base + 0xE0, 1)
end
emu:setSdCardState(true, false)
for _, base in ipairs(bases) do assert(status(base) == 0xA0) end
emu:setSdCardState(true, true)
-- The mechanical tab is host responsibility. A raw command that ignores the
-- locked input still reaches the card; it is not a permanent CSD lock.
local base = bases[1]
command(base, 16, 4)
assert(cpu:read32(base + 0xC) & (1 << 29) == 0)
cpu:write16(base + 0xD8, 2)
cpu:write16(base + 0x104, 4)
cpu:write32(base + 0x10C, 0xBEEFF00D)
command(base, 24, 1024)
assert(cpu:read32(base + 0xC) & (1 << 26) == 0)
assert(emu:runFrame() == 'frame')
assert(status(base) & 4 == 4 and status(base) & 0x80 == 0)
command(base, 17, 1024)
assert(emu:runFrame() == 'frame')
assert(cpu:read32(base + 0x10C) == 0xBEEFF00D)
-- Card control is available in ordinary callbacks and survives core resets.
local once = false
local id = callbacks:add('frame', function()
    if not once then once = true; emu:setSdCardState(false, true) end
end)
assert(emu:runFrame() == 'frame' and once)
callbacks:remove(id)
assert(not emu:getSdCardState().inserted)
emu:reset()
assert(not emu:getSdCardState().inserted and emu:getSdCardState().writeProtected)
assert(status(base) & 0xA0 == 0)
emu:stop(); emu:start()
assert(not emu:getSdCardState().inserted and emu:getSdCardState().writeProtected)
park()
-- Reinsert with the default option; changing TO restarts qualification.
emu:setSdCardState(true, false)
cpu:write16(base + 0x28, 0x40EF)
assert(emu:runFrame() == 'frame')
assert(status(base) & 0x30 == 0x30)
print('SD-CARD-STATE-API-PASS')
