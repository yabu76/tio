-- Load with: tio --script-socket unix:/tmp/tio-ipc.sock \
--              --script-init-file examples/ipc/echo.lua /dev/ttyUSB0
-- Each message is a newline-terminated JSON-RPC 2.0 message.

tio.ipc.on_message(function(client, message)
    print(string.format("IPC client %d: %s", client, message))

    -- Transport-level echo. The application is responsible for constructing
    -- JSON-RPC responses and matching their IDs.
    tio.ipc.send(client, message)
end)
