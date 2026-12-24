--TEST--
Get property hook by ref and indirect modification
--FILE--
<?php

class Test {
    public $byVal {
        get { return $this->byVal; }
        set { $this->byVal = $value; }
    }
}

$test = new Test;

try {
    $test->byVal = [];
    $test->byVal[] = 42;
} catch (\Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
var_dump($test->byVal);

try {
    $test->byVal =& $ref;
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Property Test::$byVal cannot be modified indirectly
array(0) {
}
Error: Cannot assign by reference to overloaded object
