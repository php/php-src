--TEST--
Basic set only property hook
--FILE--
<?php

class Test {
    public $_prop;
    public $prop {
        set { $this->_prop = $value; }
    }
}

$test = new Test;
$test->prop = 42;
var_dump($test->_prop);

try {
    var_dump($test->prop);
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}
try {
    var_dump(isset($test->prop));
} catch (Throwable $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
int(42)
Error: Property Test::$prop is virtual and set-only, so it cannot be read
Error: Property Test::$prop is virtual and set-only, so it cannot be read
