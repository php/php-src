--TEST--
GH-17234 (Numeric parent hook call fails with assertion)
--FILE--
<?php
class ParentC {}
class Child extends ParentC {
    public $a {
        get {
            return parent::${0}::get ();
        }
    }
}
?>
--EXPECTF--
Fatal error: Property Child::$a cannot call parent::$0::get() from a hook on a different property in %s on line %d
