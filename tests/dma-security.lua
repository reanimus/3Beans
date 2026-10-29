-- Assembled from fixtures/dma_security.s with Clang -target armv6k-none-eabi.
-- Actual ARM instructions issue both GO forms and recover the manager fault.
local words={
    0xE3A0061A,0xE5840D08,0xE5846D0C,0xE3A00000,0xE5840D04,0xE5941D00,
    0xE3110001,0x1AFFFFFC,0xE5941030,0xE5871000,0xE5941038,0xE5871004,
    0xE5941000,0xE5871008,0xE5941108,0xE587100C,0xE594110C,0xE5871010,
    0xE3A00801,0xE5840D08,0xE3A00000,0xE5840D04,0xE5941D00,0xE3110001,
    0x1AFFFFFC,0xE5941030,0xE5871014,0xE5941000,0xE5871018,0xE59F0074,
    0xE5840D08,0xE5846D0C,0xE3A00000,0xE5840D04,0xE5941D00,0xE3110001,
    0x1AFFFFFC,0xE5941108,0xE211100F,0x1AFFFFFC,0xE5941030,0xE587101C,
    0xE5941038,0xE5871020,0xE5941000,0xE5871024,0xE5941108,0xE5871028,
    0xE5941420,0xE587102C,0xE5941424,0xE5871030,0xE5941428,0xE5871034,
    0xE59F0014,0xE5901000,0xE5871038,0xE59F000C,0xE587003C,0xEAFFFFFE,
    0x01A20000,0x20075000,0x444D4153,
}
emu:start()
local trace={}
callbacks:add('dma',function(a) trace[#trace+1]=a end)
local code,program,source,dest,result=0x20070000,0x20073000,0x20074000,0x20075000,0x20076000
for _,engine in ipairs({
    {bus='ARM9',name='XDMA',base=0x1000C000,cr0=0x00167035},
    {bus='ARM11A',name='CDMA0',base=0x10200000,cr0=0x001F1075},
}) do
    local cpu=emu:getCPU(engine.bus)
    assert(cpu:read32(engine.base+0xE00)==engine.cr0)
    assert(cpu:read32(engine.base)==0x200)
    for i,word in ipairs(words) do cpu:write32(code+(i-1)*4,word) end
    for i=0,63,4 do cpu:write32(result+i,0) end
    cpu:write32(source,0x67452301);cpu:write32(dest,0xDEADBEEF)
    local bytes={}
    local function mov(reg,value)
        bytes[#bytes+1]=0xBC;bytes[#bytes+1]=reg
        for b=0,3 do bytes[#bytes+1]=(value>>(b*8))&255 end
    end
    -- Read: privileged/non-secure/instruction, ARCACHE=7.
    -- Write: privileged/non-secure/data, AWCACHE=10 (bit2 tied low).
    mov(0,source);mov(1,0x0CC17F05);mov(2,dest)
    bytes[#bytes+1]=4;bytes[#bytes+1]=8;bytes[#bytes+1]=0
    for i,byte in ipairs(bytes) do cpu:write8(program+i-1,byte) end
    cpu:writeRegister('cpsr',0xD3)
    cpu:writeRegister('r4',engine.base);cpu:writeRegister('r6',program);cpu:writeRegister('r7',result)
    cpu:writeRegister('pc',code)
    local before=#trace
    for step=1,1000 do
        if cpu:read32(result+60)==0x444D4153 then break end
        assert(cpu:step()=='step')
    end
    local expected={1,0x40000010,0x20F,0,0,0,0x200,0,0,0x200,
        1<<21,source+4,dest+4,0x0CC17F05,0x67452301,0x444D4153}
    for i,value in ipairs(expected) do
        local actual=cpu:read32(result+(i-1)*4)
        assert(actual==value,string.format('%s record[%d]=%08X, expected %08X',engine.name,i-1,actual,value))
    end
    assert(#trace==before+2,'Rejected launch transferred data or valid launch missed a beat')
    for i=1,2 do
        local a=trace[before+i]
        assert(a.engine==engine.name and a.bus==engine.bus and a.channel==1 and a.width==4)
        assert(a.address==(i==1 and source or dest) and a.value==0x67452301 and a.accessType==(i==1 and 2 or 1))
        assert(a.axiProt==(i==1 and 7 or 3) and a.axiCache==(i==1 and 7 or 10))
    end
end
console:log('DMA-SECURITY-GUEST-PASS')
