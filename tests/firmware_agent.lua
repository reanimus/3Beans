-- Runs commands from tests/test_firmware.py on stdin, answering each with one line.
local commands = {}

function commands.run(count)
    for _ = 1, tonumber(count) do
        local reason = emu:runFrame()
        if reason ~= 'frame' then return reason .. ' ' .. emu:currentFrame() end
    end
    return 'frame ' .. emu:currentFrame()
end

function commands.shot(path)
    emu:screenshot(path)
    return 'ok'
end

function commands.press(x, y)
    emu:pressScreen(tonumber(x), tonumber(y))
    return 'ok'
end

function commands.release()
    emu:releaseScreen()
    return 'ok'
end

function commands.keys(mask)
    emu:setKeys(tonumber(mask))
    return 'ok'
end

function commands.cpus()
    -- Program counters help to tell a hang from slow progress
    local result = {}
    for _, name in ipairs({'ARM9', 'ARM11A', 'ARM11B'}) do
        result[#result + 1] = string.format('%s=%08x', name, emu:getCPU(name):readRegister('pc'))
    end
    return table.concat(result, ' ')
end

emu:start()
io.stdout:write('@ready\n')
io.stdout:flush()
for line in io.lines() do
    -- Arguments are separated by tabs so that paths can contain spaces
    local words = {}
    for word in line:gmatch('[^\t]+') do words[#words + 1] = word end
    io.stdout:write('@', commands[words[1]](table.unpack(words, 2)), '\n')
    io.stdout:flush()
end
