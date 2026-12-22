--TEST--
#[\DelayedTargetValidation] with #[\Override]: non-overrides still error (set hook)
--FILE--
<?php

class DemoClass {

	public string $hooked {
		get => $this->hooked;
		#[DelayedTargetValidation]
		#[Override] // Does something here
		set => $value;
	}
}

?>
--EXPECTF--
Fatal error: Property DemoClass::$hooked has #[\Override] on its set hook, but no matching parent property operation exists in %s on line %d
