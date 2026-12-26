--TEST--
Test Uri\Rfc3986\Uri equivalence - error - comparison operators are not supported
--FILE--
<?php

$uri1 = new Uri\Rfc3986\Uri("https://example.com/foo");
$uri2 = new Uri\Rfc3986\Uri("https://example.com/foo");
$uri3 = new Uri\Rfc3986\Uri("https://example.com/bar");

try {
    var_dump($uri1 == $uri2);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($uri1 == $uri3);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($uri1 <=> $uri3);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

// The same instance and different types can be compared.
var_dump($uri1 == $uri1);
var_dump($uri1 == new Uri\WhatWg\Url("https://example.com/foo"));
var_dump($uri1 == "https://example.com/foo");
var_dump($uri1 == null);

?>
--EXPECT--
Error: Cannot compare Uri\Rfc3986\Uri objects using comparison operators, use Uri\Rfc3986\Uri::equals() instead
Error: Cannot compare Uri\Rfc3986\Uri objects using comparison operators, use Uri\Rfc3986\Uri::equals() instead
Error: Cannot compare Uri\Rfc3986\Uri objects using comparison operators, use Uri\Rfc3986\Uri::equals() instead
bool(true)
bool(false)
bool(false)
bool(false)
