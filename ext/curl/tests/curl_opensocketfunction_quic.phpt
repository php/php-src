--TEST--
CURLOPT_OPENSOCKETFUNCTION describes a QUIC endpoint with the udp scheme
--EXTENSIONS--
curl
--SKIPIF--
<?php
if (!defined('CURL_VERSION_HTTP3') || !(curl_version()['features'] & CURL_VERSION_HTTP3)) die('skip libcurl built without HTTP/3');
if (!defined('CURL_HTTP_VERSION_3ONLY')) die('skip CURL_HTTP_VERSION_3ONLY requires curl >= 7.88.0');
?>
--FILE--
<?php
/* The scheme is the socket type, so a policy can tell QUIC apart from TCP. No
 * listener is needed: the callback runs before any packet is sent. */
$ch = curl_init('https://127.0.0.1:1/');
curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
curl_setopt($ch, CURLOPT_PROXY, '');
curl_setopt($ch, CURLOPT_HTTP_VERSION, CURL_HTTP_VERSION_3ONLY);
curl_setopt($ch, CURLOPT_OPENSOCKETFUNCTION, function (CurlHandle $handle, Uri\Rfc3986\Uri $uri): bool {
    var_dump($uri->toRawString(), $uri->getScheme());
    return false;
});
var_dump(curl_exec($ch));
var_dump(curl_errno($ch) === CURLE_COULDNT_CONNECT);
?>
--EXPECT--
string(17) "udp://127.0.0.1:1"
string(3) "udp"
bool(false)
bool(true)
