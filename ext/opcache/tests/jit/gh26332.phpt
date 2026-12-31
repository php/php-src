--TEST--
GH-26332 (Function JIT frees a discarded new object whose constructor is not known at compile time)
--CREDITS--
thomasdiesenreiter
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.file_update_protection=0
opcache.jit=function
opcache.jit_buffer_size=64M
--FILE--
<?php
class Child extends Base {
    public static function make(): void {
        new self;
    }
}

class WithTrait {
    use Registers;

    public static function make(): void {
        new self;
    }
}

class Base {
    public static array $objects = [];

    public function __construct() {
        self::$objects[] = $this;
    }
}

trait Registers {
    public function __construct() {
        Base::$objects[] = $this;
    }
}

Child::make();
WithTrait::make();
$other = [new stdClass, new stdClass];

foreach (Base::$objects as $object) {
    echo $object::class, PHP_EOL;
}
?>
--EXPECT--
Child
WithTrait
