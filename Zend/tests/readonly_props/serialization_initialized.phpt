--TEST--
Readonly properties initialized before the delayed __unserialize() call remain readonly
--FILE--
<?php

class Outer {
    public readonly int $value;

    public function __construct() {
        $this->value = 1;
    }

    public function __unserialize(array $data): void {
        try {
            $this->value = $data['value'];
        } catch (Error $e) {
            echo $e::class, ": ", $e->getMessage(), PHP_EOL;
        }
    }
}

class Inner {
    public function __unserialize(array $data): void {
        // The __unserialize() method of the outer object was not called yet.
        $data['outer']->__construct();
    }
}

var_dump(unserialize('O:5:"Outer":2:{s:5:"inner";O:5:"Inner":1:{s:5:"outer";r:1;}s:5:"value";i:2;}'));

?>
--EXPECTF--
Error: Cannot modify readonly property Outer::$value
object(Outer)#%d (1) {
  ["value"]=>
  int(1)
}
