--TEST--
Test Uri\WhatWg\UrlBuilder::setUsername() - error - with file base URL
--FILE--
<?php

$base = new Uri\WhatWg\Url('file:///base/path');

$builder = new Uri\WhatWg\UrlBuilder()
    ->setHost('example.net')
    ->setUsername('user');

try {
    $builder->build($base);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Uri\WhatWg\InvalidUrlException: The specified URL cannot have username
