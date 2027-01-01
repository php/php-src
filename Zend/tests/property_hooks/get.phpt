--TEST--
Basic get only property hook
--FILE--
<?php

class Test {
    public $prop {
        get { return 42; }
    }
}

$test = new Test;
var_dump($test->prop);

try {
    $test->prop = 0;
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
int(42)
Error: Property Test::$prop is virtual and get-only, so it cannot be written
