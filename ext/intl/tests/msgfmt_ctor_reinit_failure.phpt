--TEST--
MessageFormatter::__construct() failure on an existing object keeps a usable state
--EXTENSIONS--
intl
--INI--
date.timezone=Asia/Tokyo
--FILE--
<?php

$mf = new MessageFormatter('en_US', '{0}');
try {
    $mf->__construct('en_US', '{0');
} catch (Throwable $e) {
    echo $e::class, PHP_EOL;
}
var_dump($mf->getPattern());
var_dump($mf->format(['x']));

$mf = (new ReflectionClass(MessageFormatter::class))->newInstanceWithoutConstructor();
try {
    $mf->__construct('en_US', '{0');
} catch (Throwable $e) {
    echo $e::class, PHP_EOL;
}
try {
    $mf->format(['x']);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), PHP_EOL;
}

$mf = new MessageFormatter('en_US', '{0,time,long}');
$first = $mf->format([0]);
$mf->__construct('en_US', '[{0,time,long}]');
var_dump($mf->format([0]) === '[' . $first . ']');
?>
--EXPECT--
IntlException
string(3) "{0}"
string(1) "x"
IntlException
Error: Found unconstructed MessageFormatter
bool(true)
