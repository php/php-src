--TEST--
ReflectionProperty raw access diagnostics for a get-only virtual property
--FILE--
<?php

class Test {
    public $prop { get => 42; }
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
Error: Property Test::$prop is virtual and get-only, so it cannot be written
Error: Property Test::$prop has no backing value and cannot be used with getRawValue()
