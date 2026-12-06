--TEST--
Test Uri\WhatWg\UrlBuilder::build() - error - host contains a null byte
--FILE--
<?php

$builder = (new Uri\WhatWg\UrlBuilder())
    ->setScheme("https")
    ->setHost("\0bébé.be");

try {
    $builder->build();
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Uri\WhatWg\InvalidUrlException: The specified host is malformed (DomainInvalidCodePoint)
