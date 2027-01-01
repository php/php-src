--TEST--
ZE2 An interface cannot have properties
--FILE--
<?php

interface if_a {
    public $member;
}
?>
--EXPECTF--
Fatal error: Property if_a::$member must declare a hook because it is in an interface in %s on line %d
