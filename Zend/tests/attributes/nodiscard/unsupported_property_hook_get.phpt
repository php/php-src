--TEST--
#[\NoDiscard]: Not allowed on 'get' property hook.
--FILE--
<?php

class Clazz {
	public string $test {
		#[\NoDiscard]
		get {
			return 'asd';
		}
	}
}

$cls = new Clazz();
$cls->test;

?>
--EXPECTF--
Fatal error: Property Clazz::$test cannot use #[\NoDiscard] on a hook in %s on line %d
