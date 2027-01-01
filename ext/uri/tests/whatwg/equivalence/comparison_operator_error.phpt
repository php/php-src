--TEST--
Test Uri\WhatWg\Url equivalence - error - comparison operators are not supported
--FILE--
<?php

$url1 = new Uri\WhatWg\Url("https://example.com/foo");
$url2 = new Uri\WhatWg\Url("https://example.com/foo");
$url3 = new Uri\WhatWg\Url("https://example.com/bar");

try {
    var_dump($url1 == $url2);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($url1 == $url3);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($url1 <=> $url3);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

// The same instance and different types can be compared.
var_dump($url1 == $url1);
var_dump($url1 == new Uri\Rfc3986\Uri("https://example.com/foo"));
var_dump($url1 == "https://example.com/foo");
var_dump($url1 == null);

?>
--EXPECT--
Error: Cannot compare Uri\WhatWg\Url objects using comparison operators, use Uri\WhatWg\Url::equals() instead
Error: Cannot compare Uri\WhatWg\Url objects using comparison operators, use Uri\WhatWg\Url::equals() instead
Error: Cannot compare Uri\WhatWg\Url objects using comparison operators, use Uri\WhatWg\Url::equals() instead
bool(true)
bool(false)
bool(false)
bool(false)
