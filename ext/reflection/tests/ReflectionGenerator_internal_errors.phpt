--TEST--
ReflectionGenerator errors with a generator implemented internally
--EXTENSIONS--
zend_test
--FILE--
<?php

$gen = zend_test_native_generator_range(1);
$ref = new ReflectionGenerator($gen);

foreach (['getExecutingLine', 'getExecutingFile'] as $method) {
    try {
        var_dump($ref->$method());
    } catch (ReflectionException $e) {
        echo $e->getMessage(), "\n";
    }
}

foreach ($gen as $_);

foreach (['getExecutingLine', 'getExecutingFile', 'getTrace', 'getThis', 'getExecutingGenerator'] as $method) {
    try {
        var_dump($ref->$method());
    } catch (ReflectionException $e) {
        echo $e->getMessage(), "\n";
    }
}

?>
--EXPECT--
Cannot fetch information from a generator that is implemented internally
Cannot fetch information from a generator that is implemented internally
Cannot fetch information from a closed Generator
Cannot fetch information from a closed Generator
Cannot fetch information from a closed Generator
Cannot fetch information from a closed Generator
Cannot fetch information from a closed Generator
