--TEST--
Unix domain socket: peer name of an unnamed (unbound) client is empty
--SKIPIF--
<?php
if (array_search("unix", stream_get_transports()) === false)
    die('SKIP No support for UNIX domain sockets.');
?>
--FILE--
<?php
$path = sys_get_temp_dir() . "/php_unix_peername_" . uniqid() . ".sock";

$server = stream_socket_server("unix://$path", $errno, $errstr);
if (!$server) {
    die("Unable to create AF_UNIX socket: $errstr");
}

/* The client never bind()s, so the kernel reports an address of length
 * sizeof(sa_family_t) with no sun_path. */
$client = stream_socket_client("unix://$path", $errno, $errstr);
if (!$client) {
    die("Unable to connect: $errstr");
}

$peer = null;
$conn = stream_socket_accept($server, 5, $peer);
var_dump((bool) $conn);
/* Some platforms (e.g. FreeBSD) report an unnamed peer as a zeroed sun_path. */
var_dump(trim((string) $peer, "var_dump($peer === null || $peer === "");") === "");

fclose($conn);
fclose($client);
fclose($server);
@unlink($path);
?>
--EXPECT--
bool(true)
bool(true)
