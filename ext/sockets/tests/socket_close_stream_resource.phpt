--TEST--
socket_close(): releases the stream resource of an exported or imported Socket
--EXTENSIONS--
sockets
--FILE--
<?php

$before = count(get_resources());
for ($i = 0; $i < 10; $i++) {
    $socket = socket_create(AF_INET, SOCK_STREAM, SOL_TCP);
    $stream = socket_export_stream($socket);
    socket_close($socket);
    unset($socket, $stream);
}
var_dump(count(get_resources()) - $before);

$before = count(get_resources());
for ($i = 0; $i < 10; $i++) {
    $socket = socket_create(AF_INET, SOCK_STREAM, SOL_TCP);
    // socket_import_stream() needs a bound socket on Windows to get its family
    socket_bind($socket, '127.0.0.1');
    $stream = socket_export_stream($socket);
    $imported = socket_import_stream($stream);
    socket_close($imported);
    unset($socket, $stream, $imported);
}
var_dump(count(get_resources()) - $before);

?>
--EXPECT--
int(0)
int(0)
