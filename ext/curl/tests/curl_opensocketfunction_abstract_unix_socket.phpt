--TEST--
CURLOPT_OPENSOCKETFUNCTION describes an abstract UNIX socket with its leading NUL byte as %00
--EXTENSIONS--
curl
--SKIPIF--
<?php
if (!defined('CURLOPT_ABSTRACT_UNIX_SOCKET')) die('skip CURLOPT_ABSTRACT_UNIX_SOCKET not available');
if (PHP_OS_FAMILY === 'Windows') die('skip UNIX domain sockets');
?>
--FILE--
<?php
/* An abstract name is not a path but opaque bytes. Its leading NUL byte is %00,
 * which tells it apart from a filesystem path, and its slashes are encoded: it
 * is a single segment, which normalization leaves alone. The callback runs
 * before connect(), so this needs no support for abstract sockets. */
function probe(string $name): void {
    $ch = curl_init('http://localhost/');
    curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
    curl_setopt($ch, CURLOPT_ABSTRACT_UNIX_SOCKET, $name);
    curl_setopt($ch, CURLOPT_OPENSOCKETFUNCTION, function (CurlHandle $handle, Uri\Rfc3986\Uri $uri) use ($name): bool {
        var_dump($uri->toRawString(), $uri->toString(), $uri->getHost(), $uri->getPort());
        var_dump(rawurldecode($uri->getRawPath()) === "\0" . $name);
        return false;
    });
    var_dump(curl_exec($ch));
    var_dump(curl_errno($ch) === CURLE_COULDNT_CONNECT);
}

probe('php-curl');
probe('x/../run/docker.sock');
probe('..');
?>
--EXPECT--
string(16) "unix:%00php-curl"
string(16) "unix:%00php-curl"
NULL
NULL
bool(true)
bool(false)
bool(true)
string(34) "unix:%00x%2F..%2Frun%2Fdocker.sock"
string(34) "unix:%00x%2F..%2Frun%2Fdocker.sock"
NULL
NULL
bool(true)
bool(false)
bool(true)
string(10) "unix:%00.."
string(10) "unix:%00.."
NULL
NULL
bool(true)
bool(false)
bool(true)
