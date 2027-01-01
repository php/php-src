--TEST--
CURLOPT_OPENSOCKETFUNCTION: no address is tried after a callback that removed itself threw
--EXTENSIONS--
curl
--FILE--
<?php
include 'keepalive_server.inc';

/* The server answers with the number of connections it has accepted. It
 * listens on the second address of the host: once the callback has thrown on
 * the first one, libcurl moves on to it within the same curl_exec() call. */
$url = curl_keepalive_server_start() . '/';
$port = parse_url($url, PHP_URL_PORT);

$calls = 0;
$ch = curl_init("http://example.test:$port/");
curl_setopt($ch, CURLOPT_RESOLVE, ["example.test:$port:127.0.0.2,127.0.0.1"]);
curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
curl_setopt($ch, CURLOPT_PROXY, '');
curl_setopt($ch, CURLOPT_OPENSOCKETFUNCTION, function (CurlHandle $handle, Uri\Rfc3986\Uri $uri) use (&$calls): bool {
    $calls++;
    echo $uri->toRawString() === "tcp://127.0.0.2:" . $uri->getPort() ? "first address\n" : "unexpected address\n";
    curl_setopt($handle, CURLOPT_OPENSOCKETFUNCTION, null);
    throw new Exception('refused');
});

try {
    var_dump(curl_exec($ch));
} catch (Exception $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}
var_dump(curl_errno($ch) === CURLE_COULDNT_CONNECT);

echo "\nThe callback is removed for the next transfer, which is the first to connect\n";
curl_setopt($ch, CURLOPT_URL, $url);
curl_setopt($ch, CURLOPT_FRESH_CONNECT, true);
var_dump(curl_exec($ch), $calls);

echo "Done";
?>
--EXPECT--
first address
Exception: refused
bool(true)

The callback is removed for the next transfer, which is the first to connect
string(1) "1"
int(1)
Done
