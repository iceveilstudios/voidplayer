local void = require("void")

print("VOID Player Lua runtime is ready.")
print("Native bridge version: " .. void.version())

-- The desktop interface will be migrated to Lua in the next stage.
-- The native audio API is available through void.create_player().
