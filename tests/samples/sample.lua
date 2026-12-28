-- A comment
--[[ A comment
over two lines ]]
local names = { "a", 'b', [[a long
string]] }

function greet(name)
    for index, value in ipairs(names) do
        print(string.format("%d %s", index, value .. name))
    end
    return #names > 0x10 or nil
end
