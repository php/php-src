--TEST--
CURLOPT_OPENSOCKETFUNCTION describes IPv4 and IPv6 endpoints as a URI
--EXTENSIONS--
curl
--SKIPIF--
<?php
if (!(curl_version()['features'] & CURL_VERSION_IPV6)) die('skip libcurl built without IPv6');
/* The IPv6 probes below rely on libcurl attempting a literal ::1 address, which
 * it will not do on a host without a usable IPv6 loopback. */
$s = @stream_socket_server('tcp://[::1]:0', $errno, $errstr);
if ($s === false) die('skip no IPv6 loopback available');
fclose($s);
?>
--FILE--
<?php
/* No listener is needed: the callback runs before connect(). Proxies from the
 * environment are ignored, or the callback would see the proxy instead. */
function probe(string $url): void {
    $ch = curl_init();
    curl_setopt($ch, CURLOPT_URL, $url);
    curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
    curl_setopt($ch, CURLOPT_PROXY, '');
    curl_setopt($ch, CURLOPT_OPENSOCKETFUNCTION, function (CurlHandle $handle, Uri\Rfc3986\Uri $uri): bool {
        var_dump($uri->toRawString(), $uri->getScheme(), $uri->getHost(), $uri->getPort(), $uri->getRawPath());
        return false;
    });
    curl_exec($ch);
}

echo "IPv4 literal\n";
probe('http://127.0.0.1:1/');

/* The callback is given the address libcurl connects to, whatever notation
 * the URL used for it. */
echo "\nIPv4 address, integer form\n";
probe('http://2130706433:1/');

echo "\nIPv4 address, hexadecimal form\n";
probe('http://0x7f.1:1/');

echo "\nIPv6 literal\n";
probe('http://[::1]:1/');

/* An IPv4-mapped IPv6 address reaches IPv4 from an AF_INET6 socket. Both forms
 * normalise to the same host. An IPv6 host keeps the brackets of the URI
 * syntax, and Uri\Rfc3986\Uri writes it in full in its string forms. */
echo "\nIPv4-mapped IPv6 address\n";
probe('http://[::ffff:127.0.0.1]:1/');

echo "\nIPv4-mapped IPv6 address, hexadecimal form\n";
probe('http://[::ffff:7f00:1]:1/');

echo "Done";
?>
--EXPECT--
IPv4 literal
string(17) "tcp://127.0.0.1:1"
string(3) "tcp"
string(9) "127.0.0.1"
int(1)
string(0) ""

IPv4 address, integer form
string(17) "tcp://127.0.0.1:1"
string(3) "tcp"
string(9) "127.0.0.1"
int(1)
string(0) ""

IPv4 address, hexadecimal form
string(17) "tcp://127.0.0.1:1"
string(3) "tcp"
string(9) "127.0.0.1"
int(1)
string(0) ""

IPv6 literal
string(49) "tcp://[0000:0000:0000:0000:0000:0000:0000:0001]:1"
string(3) "tcp"
string(5) "[::1]"
int(1)
string(0) ""

IPv4-mapped IPv6 address
string(49) "tcp://[0000:0000:0000:0000:0000:ffff:7f00:0001]:1"
string(3) "tcp"
string(18) "[::ffff:127.0.0.1]"
int(1)
string(0) ""

IPv4-mapped IPv6 address, hexadecimal form
string(49) "tcp://[0000:0000:0000:0000:0000:ffff:7f00:0001]:1"
string(3) "tcp"
string(18) "[::ffff:127.0.0.1]"
int(1)
string(0) ""
Done
