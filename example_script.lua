-- Example Lua script for hexed
-- This script demonstrates basic hex editor operations

print("=== Hexed Lua Script Example ===")

-- Read and display the first 16 bytes
print("First 16 bytes:")
for i = 0, 15 do
    local byte = read_byte(i)
    print(string.format("Offset %02d: 0x%02X (%d)", i, byte, byte))
end

-- Check if this looks like a PNG file (PNG signature: 89 50 4E 47 0D 0A 1A 0A)
print("\nChecking for PNG signature...")
local png_sig = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A}
local is_png = true
for i = 0, 7 do
    local byte = read_byte(i)
    if byte ~= png_sig[i + 1] then
        is_png = false
        break
    end
end

if is_png then
    print("This appears to be a PNG file!")
    
    -- Read IHDR chunk length (big-endian 32-bit at offset 8)
    local length = read_byte(8) * 16777216 + read_byte(9) * 65536 + read_byte(10) * 256 + read_byte(11)
    print("IHDR chunk length: " .. length)
    
    -- Read IHDR type (4 bytes at offset 12)
    local ihdr_type = ""
    for i = 12, 15 do
        ihdr_type = ihdr_type .. string.char(read_byte(i))
    end
    print("IHDR type: '" .. ihdr_type .. "'")
else
    print("Not a PNG file")
end

-- Example: Patch the first byte (if it's not a PNG)
if not is_png then
    print("\nPatching first byte to 0x42...")
    local old_byte = read_byte(0)
    write_byte(0, 0x42)
    print(string.format("Changed byte 0 from 0x%02X to 0x42", old_byte))
end

print("=== Script completed ===") 