-- SD 2.00 block/error regressions. TESTDIR and the backing paths are supplied
-- by test_scripting.py. Only dedicated synthetic images are used.
emu:start()
local cpu = emu:getCPU('ARM9')
cpu:write32(0x20070000, 0xEAFFFFFE)
cpu:writeRegister('pc', 0x20070000)
local ERROR, RANGE, ADDRESS, LENGTH = 0xE0000000, 1 << 31, 1 << 30, 1 << 29
local function base(c) return 0x10006000 + c * 0x1000 end
local function tick()
    for _ = 1, 3 do assert(cpu:step() == 'step') end
end
local function cmd(c, n, arg)
    cpu:write32(base(c) + 4, arg or 0)
    cpu:write16(base(c), n)
    return cpu:read32(base(c) + 0xC)
end
local function select(c, p) cpu:write16(base(c) + 2, p) end
local function clear(c) cpu:write32(base(c) + 0x1C, 0) end
local function irq(c) return cpu:read32(base(c) + 0x1C) end
local function host(c, len, wide)
    cpu:write16(base(c) + 0xD8, wide and 2 or 0)
    cpu:write16(base(c) + 0x100, (wide and 2 or 0) | (1 << 10))
    cpu:write16(base(c) + 0x26, len)
    cpu:write16(base(c) + 0x104, len)
end
local function drain(c, len, wide, ignorePadding)
    local result, width = {}, wide and 4 or 2
    for i = 0, len - 1, width do
        local value = wide and cpu:read32(base(c) + 0x10C) or cpu:read16(base(c) + 0x30)
        for b = 0, math.min(width, len-i)-1 do result[i+b+1] = (value >> (b*8)) & 255 end
        if i + width > len and not ignorePadding then assert(value >> ((len-i)*8) == 0, 'Read FIFO tail was not padded') end
    end
    return result
end
local function fill(c, bytes, wide)
    local width = wide and 4 or 2
    for i = 1, #bytes, width do
        local value = 0
        for b = 0, width-1 do value = value | ((bytes[i+b] or 0xD5) << (b*8)) end
        if wide then cpu:write32(base(c) + 0x10C, value) else cpu:write16(base(c) + 0x30, value) end
    end
end
local function read(c, p, addr, len, wide, setLength)
    select(c, p)
    if setLength ~= false then assert(cmd(c, 16, len) & ERROR == 0) end
    host(c, len, wide); clear(c)
    assert(cmd(c, 17, addr) & ERROR == 0, 'Valid read rejected')
    tick()
    assert(irq(c) & (1 << 2) == 0, 'Read completed before FIFO consumption')
    local bytes = drain(c, len, wide)
    assert(irq(c) & (1 << 2) ~= 0, 'Read did not complete')
    return bytes
end
local function write(c, p, addr, bytes, wide)
    select(c, p); assert(cmd(c, 16, #bytes) & ERROR == 0)
    host(c, #bytes, wide); clear(c)
    assert(cmd(c, 24, addr) & ERROR == 0, 'Valid write rejected')
    fill(c, bytes, wide); tick()
    assert(irq(c) & (1 << 2) ~= 0, 'Write did not complete')
end

if not HIGH_CAPACITY then
    -- Every short length, including non-word and non-power-of-two sizes.
    for c = 0, 1 do for p = 0, 1 do for _, wide in ipairs({false,true}) do
        select(c, p); cmd(c, 0); cmd(c, 7, 1)
        local expected = read(c, p, 1024, 512, wide)
        for len = 1, 512 do
            local offset = (512-len)//2
            local payload = {}
            for j = 1, len do payload[j] = (j*13 + len*7 + c*31 + p*17) & 255 end
            write(c, p, 1024+offset, payload, wide)
            local actual = read(1-c, p, 1024+offset, len, wide, false)
            for j = 1, len do
                assert(actual[j] == payload[j], 'Short transfer changed a payload byte')
                expected[offset+j] = payload[j]
            end
            actual = read(c, p, 1024, 512, wide)
            for j = 1, 512 do assert(actual[j] == expected[j], 'FIFO padding changed a guard byte') end
        end
    end end end
end

for c = 0, 1 do for _, wide in ipairs({false,true}) do
    select(c, 0); cmd(c, 0)
    if HIGH_CAPACITY then
        cmd(c, 55); assert(cmd(c, 0x40+41, 0x40FF8000) & 0xC0000000 == 0xC0000000)
    end
    cmd(c, 7, 1)
    if HIGH_CAPACITY then
        assert(cmd(c,16,7) & ERROR == 0)
        read(c,0,1,512,wide,false) -- CMD16 does not shorten HC memory blocks.
    end
    local len = HIGH_CAPACITY and 512 or 7
    assert(cmd(c, 16, len) & ERROR == 0)
    for _, bad in ipairs({0,513,1024,0xFFFFFFFE,0xFFFFFFFF}) do
        host(c, len, wide); clear(c)
        assert(cmd(c, 16, bad) & ERROR == LENGTH, 'CMD16 did not reject invalid byte length')
        assert(irq(c) & 1 ~= 0 and irq(c) & 0x8B7F0004 == 0, 'Card length error became a controller error')
        assert(cpu:read32(base(c)+0x2C) == 0x2000)
        assert(cmd(c, 13) & ERROR == 0, 'Reported card error did not clear')
        -- Read without another CMD16 proves the prior length survived failure.
        read(1-c, 0, HIGH_CAPACITY and 1 or 512, len, wide, false)
        select(c, 0)
    end
    -- The card still reports (and clears) its R1 when capture is disabled.
    local previous=cpu:read32(base(c)+0xC)
    cmd(c,0x300+16,513)
    assert(cpu:read32(base(c)+0xC)==previous and cmd(c,13)&ERROR==0)
    cpu:write16(base(c)+0xE0,0); cpu:write16(base(c)+0xE0,1)
    read(c,0,HIGH_CAPACITY and 1 or 512,len,wide,false) -- host reset retains CMD16
    -- NAND and SD have distinct CMD16 state, shared by the two controllers.
    select(c, 1); assert(cmd(c, 16, 11) & ERROR == 0)
    read(1-c, 1, 0, 11, wide, false)
    read(c, 0, HIGH_CAPACITY and 0 or 512, len, wide, false)

    local last = HIGH_CAPACITY and SD_CAPACITY//512-1 or SD_CAPACITY-512
    select(1-c,0)
    read(c, 0, last, 512, wide)
    for _, address in ipairs({HIGH_CAPACITY and last+1 or SD_CAPACITY,0xFFFFFFFF}) do
        for _, command in ipairs({17,18,24,25}) do
            host(c, 512, wide); clear(c)
            assert(cmd(c, command, address) & RANGE ~= 0, 'Out-of-range command accepted')
            assert(irq(c) & 1 ~= 0 and irq(c) & 0x8B7F0004 == 0, 'Card range error became transport failure')
            if command>=24 then
                local ignored={}; for j=1,512 do ignored[j]=0xA7 end
                fill(c,ignored,wide); tick(); drain(c,512,wide)
            end
            tick(); assert(irq(c) & (1 << 2) == 0, 'Rejected command completed data')
            assert(cmd(1-c, 13) & ERROR == 0, 'R1 error leaked after its report')
        end
    end
    -- Multi-block reads keep the valid last block, then fail at the next one.
    host(c, 512, wide); clear(c); cpu:write16(base(c)+0xA, 2)
    assert(cmd(c, 18, last) & ERROR == 0)
    tick(); drain(c, 512, wide); tick()
    assert(irq(c) & (1 << 19) ~= 0 and irq(c) & (1 << 2) == 0)
    assert(cpu:read32(base(c)+0x2C) == 0x102000, 'Missing read data-start timeout detail')
    local status = cmd(1-c, 13)
    assert(status & RANGE ~= 0 and (status >> 9) & 15 == 5, 'Lost late read error/DATA state')
    select(1-c, 0); cmd(1-c, 12)
    assert(cmd(c, 13) & ERROR == 0 and (cmd(c,13) >> 9) & 15 == 4)
    assert(irq(c)&(1<<19)~=0 and cpu:read32(base(c)+0x2C)==0x2000,
           'New command did not separate sticky IRQ from transient error details')

    -- Multi-block writes preserve the valid last block, reject its successor.
    host(c, 512, wide); clear(c); cpu:write16(base(c)+0xA, 2)
    assert(cmd(c, 25, last) & ERROR == 0)
    local payload = {}; for j=1,512 do payload[j]=(j*19+c)&255 end
    fill(c, payload, wide); tick(); fill(c, payload, wide); tick()
    assert(irq(c) & (1 << 19) ~= 0 and irq(c) & (1 << 2) == 0)
    assert(cpu:read32(base(c)+0x2C) == 0x202000, 'Missing write CRC-status timeout detail')
    status = cmd(c, 12)
    assert(status & RANGE ~= 0, 'Stop did not report late write error')
    -- FIFO contents are drained explicitly; card/host reset retain FIFO data.
    drain(c, 512, wide); cmd(c, 0)
    if HIGH_CAPACITY then cmd(c,55); cmd(c,0x40+41,0x40FF8000) end
    cmd(c,7,1)
    local actual = read(c,0,last,512,wide)
    for j=1,512 do assert(actual[j]==payload[j]) end
    select(c,1); host(c,512,wide); clear(c)
    assert(cmd(c,24,0x20000)&RANGE~=0, 'NAND write escaped its capacity')
    fill(c,payload,wide); tick(); drain(c,512,wide)
    assert(irq(c)&(1<<2)==0)
    select(c,0)
end end

if not HIGH_CAPACITY then
    for c=0,1 do for _,wide in ipairs({false,true}) do
        select(c,0); cmd(c,0); cmd(c,7,1); cmd(c,16,7)
        host(c,7,wide); clear(c)
        assert(cmd(c,24,509) & ERROR == ADDRESS, 'Misaligned write accepted')
        assert(irq(c) & (1 << 2) == 0)
        -- A first boundary-crossing read: valid prefix, invalid tail and CRC.
        host(c,7,wide); clear(c); assert(cmd(c,17,509) & ERROR == 0)
        tick(); local bytes=drain(c,7,wide)
        assert(irq(c) & (1 << 17) ~= 0 and irq(c) & (1 << 2) == 0)
        assert(cpu:read32(base(c)+0x2C)==0x2400, 'Read CRC was classified as response CRC')
        for j=4,7 do assert(bytes[j]==0) end -- chosen invalid-byte pattern
        select(1-c,0); local status=cmd(1-c,12)
        assert(status & ADDRESS ~= 0 and cmd(c,13) & ERROR == 0)
        local valid=read(c,0,509,3,wide)
        for j=1,3 do assert(valid[j]==bytes[j], 'Valid misaligned-read prefix changed') end

        -- A later partial block crosses a boundary: no partial second packet.
        cmd(c,16,7); host(c,7,wide); clear(c); cpu:write16(base(c)+0xA,2)
        assert(cmd(c,18,502) & ERROR==0)
        tick(); drain(c,7,wide); tick()
        assert(irq(c) & (1<<19)~=0 and irq(c) & (1<<2)==0)
        assert(cmd(c,12) & ADDRESS~=0)

        -- Port/length changes after CMD17/CMD24 cannot redirect an in-flight
        -- packet to the other backing device or alter its byte count.
        local wanted=read(c,0,1200,5,wide)
        host(c,5,wide); clear(c); assert(cmd(c,17,1200) & ERROR==0)
        select(c,1); cmd(c,16,9); tick()
        local got=drain(c,5,wide)
        for j=1,5 do assert(got[j]==wanted[j]) end
        select(c,0); cmd(c,16,5); host(c,5,wide); clear(c)
        assert(cmd(c,24,1200) & ERROR==0)
        select(c,1); cmd(c,16,13)
        fill(c,wanted,wide); tick()
        got=read(c,0,1200,5,wide)
        for j=1,5 do assert(got[j]==wanted[j]) end

        -- Both controller interfaces address the same card. A STOP or card
        -- reset on one interface cancels its pending work on the other.
        host(c,5,wide); clear(c); cmd(c,17,1200)
        select(1-c,0); cmd(1-c,12); tick()
        assert(irq(c) & ((1<<24)|(1<<2))==0, 'Other-controller STOP left a pending read')
        host(c,5,wide); clear(c); cmd(c,24,1200)
        local replacement={1,2,3,4,5}; fill(c,replacement,wide)
        cmd(1-c,0); tick()
        assert(irq(c) & (1<<2)==0, 'Other-controller reset left a pending write')
        cmd(c,7,1); got=read(c,0,1200,5,wide)
        for j=1,5 do assert(got[j]==wanted[j], 'Cancelled write reached storage') end

        select(c,1); cmd(c,7,0) -- NAND standby, separate from the active SD job.
        select(c,0); cmd(c,16,5); host(c,5,wide); clear(c)
        cmd(c,24,1200); fill(c,replacement,wide)
        select(c,1); cpu:write16(base(c)+8,1); tick()
        assert((cmd(c,13)>>9)&15==3, 'Stop-action changed the newly selected device')
        select(c,0); assert((cmd(c,13)>>9)&15==4, 'Stop-action left the original device receiving')
        assert(irq(c)&(1<<2)==0)
        cpu:write16(base(c)+8,0); drain(c,5,wide,true)
        got=read(c,0,1200,5,wide)
        for j=1,5 do assert(got[j]==wanted[j], 'Stopped write reached storage') end
    end end
end
console:log('SD-BLOCKS-PASS')
