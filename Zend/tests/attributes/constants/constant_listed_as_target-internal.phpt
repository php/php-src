--TEST--
Constants listed in valid targets when used wrong (internal attribute)
--FILE--
<?php

class Demo {
	#[Deprecated]
	public $value;
}

?>
--EXPECTF--
Fatal error: Attribute "Deprecated" cannot target property (allowed targets: class, function, method, class constant, parameter, constant) in %s on line %d
