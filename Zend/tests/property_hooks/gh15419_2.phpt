--TEST--
GH-15419: Readonly classes may not declare promoted properties with hooks
--FILE--
<?php

readonly class C {
    public function __construct(
        public int $prop { set => $value; },
    ) {}
}

?>
--EXPECTF--
Fatal error: Property C::$prop is readonly and cannot declare hooks in %s on line %d
