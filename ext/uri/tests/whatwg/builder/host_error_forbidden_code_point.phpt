--TEST--
Test Uri\WhatWg\UrlBuilder::build() - error - host contains a forbidden host code point
--FILE--
<?php

$builder = (new Uri\WhatWg\UrlBuilder())
    ->setScheme("https")
    ->setHost("exa mple.com");

try {
    $builder->build();
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Uri\WhatWg\InvalidUrlException: The specified host is malformed (DomainInvalidCodePoint)
