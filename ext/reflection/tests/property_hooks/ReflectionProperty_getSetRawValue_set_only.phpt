--TEST--
ReflectionProperty raw access diagnostics for a set-only virtual property
--FILE--
<?php

class Test {
    public $prop { set {} }
}

$object = new Test();
$property = new ReflectionProperty(Test::class, 'prop');

try {
    $property->setRawValue($object, 42);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

try {
    var_dump($property->getRawValue($object));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property Test::$prop has no backing value and cannot be used with setRawValue()
Error: Property Test::$prop is virtual and set-only, so it cannot be read
