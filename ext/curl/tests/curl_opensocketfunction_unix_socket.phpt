--TEST--
CURLOPT_OPENSOCKETFUNCTION describes a UNIX socket as a unix: URI
--EXTENSIONS--
curl
--SKIPIF--
<?php
if (!defined('CURLOPT_UNIX_SOCKET_PATH')) die('skip CURLOPT_UNIX_SOCKET_PATH not available');
if (PHP_OS_FAMILY === 'Windows') die('skip UNIX domain sockets');
?>
--FILE--
<?php
/* A unix: URI has no authority: no host and no port, which tells a socket path
 * apart from an IP address whatever it is named. The path is percent-encoded,
 * slashes excepted. A path with a "." or ".." segment is refused with an
 * Error, without calling the callback. No socket is created, since the callback
 * refuses it. */
function probe(string $path): void {
    $called = false;
    $ch = curl_init();
    curl_setopt($ch, CURLOPT_URL, 'http://localhost/');
    curl_setopt($ch, CURLOPT_RETURNTRANSFER, true);
    curl_setopt($ch, CURLOPT_UNIX_SOCKET_PATH, $path);
    curl_setopt($ch, CURLOPT_OPENSOCKETFUNCTION, function (CurlHandle $handle, Uri\Rfc3986\Uri $uri) use ($path, &$called): bool {
        $called = true;
        var_dump($uri->toRawString());
        var_dump($uri->getScheme(), $uri->getHost(), $uri->getPort());
        var_dump(rawurldecode($uri->getRawPath()) === $path);
        /* The normalized forms describe the same socket as the raw ones. */
        var_dump($uri->getPath() === $uri->getRawPath() && $uri->toString() === $uri->toRawString());
        return false;
    });
    try {
        var_dump(curl_exec($ch));
    } catch (Error $e) {
        echo $e::class, ': ', $e->getMessage(), PHP_EOL;
    }
    var_dump(curl_errno($ch) === CURLE_COULDNT_CONNECT);
    if (!$called) {
        echo "refused without calling the callback\n";
    }
}

echo "Absolute path\n";
probe('/tmp/php-curl.sock');

echo "\nRelative path that looks like an IP address\n";
probe('10.0.0.5');

echo "\nBytes that are not allowed in a URI\n";
probe("/tmp/php curl:%\xC3\xA9?#.sock");

/* "unix://tmp/php-curl.sock" would read as the host "tmp". */
echo "\nPath starting with two slashes\n";
probe('//tmp/php-curl.sock');

echo "\nEmpty segments and three leading slashes\n";
probe('///tmp//php-curl.sock');

echo "\nUnreserved characters are kept, the others are encoded\n";
probe('/tmp/a_b~c-d.e@f+g[h]');

/* Uri\Rfc3986\Uri removes dot segments when it normalizes, which is not how a
 * path is resolved: "link/../s" is not "s" when link is a symbolic link. */
foreach (['./php-curl.sock', '../php-curl.sock', '/tmp/./php-curl.sock', '/tmp/x/../php-curl.sock', '/tmp/..', '.'] as $path) {
    echo "\nDot segment: $path\n";
    probe($path);
}

echo "\nDots that are not a segment\n";
probe('/tmp/..php-curl...sock');

echo "Done";
?>
--EXPECT--
Absolute path
string(23) "unix:/tmp/php-curl.sock"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Relative path that looks like an IP address
string(13) "unix:10.0.0.5"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Bytes that are not allowed in a URI
string(43) "unix:/tmp/php%20curl%3A%25%C3%A9%3F%23.sock"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Path starting with two slashes
string(26) "unix:/%2Ftmp/php-curl.sock"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Empty segments and three leading slashes
string(28) "unix:/%2F/tmp//php-curl.sock"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Unreserved characters are kept, the others are encoded
string(34) "unix:/tmp/a_b~c-d.e%40f%2Bg%5Bh%5D"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)

Dot segment: ./php-curl.sock
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dot segment: ../php-curl.sock
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dot segment: /tmp/./php-curl.sock
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dot segment: /tmp/x/../php-curl.sock
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dot segment: /tmp/..
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dot segment: .
Error: CURLOPT_OPENSOCKETFUNCTION cannot describe a UNIX socket path with a "." or ".." segment
bool(true)
refused without calling the callback

Dots that are not a segment
string(27) "unix:/tmp/..php-curl...sock"
string(4) "unix"
NULL
NULL
bool(true)
bool(true)
bool(false)
bool(true)
Done
