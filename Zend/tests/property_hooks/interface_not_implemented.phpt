--TEST--
Property hook in interfaces not implemented
--FILE--
<?php

interface I {
    public $prop { get; set; }
}

class C implements I {
}

?>
--EXPECTF--
Fatal error: Class C contains 2 abstract property hooks and must therefore be declared abstract or implement the remaining property hooks (I::$prop::get, I::$prop::set) in %s on line %d
