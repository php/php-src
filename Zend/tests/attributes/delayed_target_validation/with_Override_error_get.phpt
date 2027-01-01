--TEST--
#[\DelayedTargetValidation] with #[\Override]: non-overrides still error (get hook)
--FILE--
<?php

class DemoClass {

	public string $hooked {
		#[DelayedTargetValidation]
		#[Override] // Does something here
		get => $this->hooked;
		set => $value;
	}
}

?>
--EXPECTF--
Fatal error: Property DemoClass::$hooked has #[\Override] on its get hook, but no matching parent property operation exists in %s on line %d
