--TEST--
An IPv6 address from the URL is not sent as the SNI server name
--EXTENSIONS--
openssl
--SKIPIF--
<?php
$probe = @stream_socket_server("tcp://[::1]:0");
if (!$probe) die("skip IPv6 loopback not available");
?>
--FILE--
<?php
function client_hello_contains(string $name, array $options): bool
{
    $server = stream_socket_server("tcp://[::1]:0");
    $address = stream_socket_get_name($server, false);
    $context = stream_context_create(["ssl" => $options + ["verify_peer" => false, "verify_peer_name" => false]]);

    /* Nobody answers the handshake, so the client gives up after the timeout. */
    @stream_socket_client("ssl://$address", $errno, $errstr, 0.2, STREAM_CLIENT_CONNECT, $context);

    $hello = fread(stream_socket_accept($server, 5), 8192);
    if ($hello === "" || $hello[0] !== "\x16") {
        die("no ClientHello received");
    }
    return str_contains($hello, $name);
}

echo "URL only: ";
var_dump(client_hello_contains("::1", []));
echo "peer_name with a host name: ";
var_dump(client_hello_contains("example.com", ["peer_name" => "example.com"]));
echo "peer_name with an IPv6 address: ";
var_dump(client_hello_contains("::1", ["peer_name" => "::1"]));
?>
--EXPECT--
URL only: bool(false)
peer_name with a host name: bool(true)
peer_name with an IPv6 address: bool(true)
