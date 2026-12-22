--TEST--
No get property hook parameters
--FILE--
<?php

class Test {
    public $prop {
        get() {
            var_dump($customName);
        }
    }
}

$test = new Test();
$test->prop = 42;

?>
--EXPECTF--
Fatal error: Property Test::$prop has a get hook with a parameter list in %s on line %d
