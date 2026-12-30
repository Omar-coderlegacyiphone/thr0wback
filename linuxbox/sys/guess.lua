-- a small game in Lua: lua /usr/share/guess.lua   (copy it to /home and change it: cp /usr/share/guess.lua .  then  vi guess.lua)
math.randomseed(os.time())
local n, tries = math.random(1, 100), 0
print("I have a number from 1 to 100. Guess!")
while true do
	io.write("> ") io.flush()
	local line = io.read("l")
	if not line or line == "q" then break end
	local g = tonumber(line)
	tries = tries + 1
	if not g then print("A number, please (or q)")
	elseif g < n then print("More!")
	elseif g > n then print("Less!")
	else print("Yes! In " .. tries .. " tries.") break end
end
