-- Tells ES what the memory of the game says during a match, and shows the messages of ES. See rust/es-utils/src/versus_script.rs
local folder = os.getenv("ES_VERSUS_FOLDER")
if folder == nil then return end

local RAM = 0x8c000000   -- of the console; the definitions count from its start
local cells, last, frames = {}, nil, 0

local function read()
	local words = {}
	for i, cell in ipairs(cells) do
		local bytes = {}
		for byte = 0, cell.length - 1 do
			bytes[byte + 1] = string.format("%02x", flycast.memory.read8(RAM + cell.address + byte))
		end
		words[i] = table.concat(bytes)
	end
	return table.concat(words, " ")
end

-- ES never reads a file that is only written in part
local function write(text)
	local file = io.open(folder .. "/sample.new", "w")
	if file == nil then return end
	file:write(text, "\n")
	file:close()
	os.rename(folder .. "/sample.new", folder .. "/sample")
end

local function show()
	local file = io.open(folder .. "/say")
	if file == nil then return end
	local text = file:read("a")
	file:close()
	os.remove(folder .. "/say")
	flycast.emulator.displayNotification(text, 5000, "")
end

flycast_callbacks = {
	start = function()
		cells = {}
		local file = io.open(folder .. "/cells")
		if file == nil then return end
		for address, length in file:read("a"):gmatch("(%x+) (%d+)") do
			cells[#cells + 1] = { address = tonumber(address, 16), length = tonumber(length) }
		end
		file:close()
	end,

	vblank = function()
		-- Flycast can play an image again when the other player did something else than what it guessed
		local text = read()
		if text ~= last then
			last = text
			write(text)
		end
		frames = frames + 1
		if frames % 30 == 0 then show() end
	end,
}
