--TEST--
GH-26632 (Connecting with an infinite timeout stops after the first address)
--SKIPIF--
<?php
foreach (['127.0.0.1', '[::1]'] as $address) {
    $server = @stream_socket_server("tcp://$address:0") or die("skip cannot listen on $address");
    $name = str_replace($address, 'localhost', stream_socket_get_name($server, false));
    @stream_socket_client("tcp://$name", timeout: 10) or die("skip localhost does not resolve to $address");
}
?>
--INI--
default_socket_timeout=-1
--FILE--
<?php
// Whichever address localhost resolves to first, one of the servers only listens on the other
foreach (['127.0.0.1', '[::1]'] as $address) {
    $server = stream_socket_server("tcp://$address:0");
    $name = str_replace($address, 'localhost', stream_socket_get_name($server, false));
    var_dump(stream_socket_client("tcp://$name"));
}
?>
--EXPECTF--
resource(%d) of type (stream)
resource(%d) of type (stream)
