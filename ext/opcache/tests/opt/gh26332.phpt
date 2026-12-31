--TEST--
GH-26332 (Escape analysis misses trait members of a class that is not linked yet)
--CREDITS--
Arnaud Le Blanc
--EXTENSIONS--
opcache
--INI--
opcache.enable=1
opcache.enable_cli=1
opcache.optimization_level=-1
opcache.file_update_protection=0
--FILE--
<?php
class WithConstructor {
    use Constructor;

    public $a;

    public static function make(): void {
        $o = new self;
        $o->a = 1;
    }
}

class WithDestructor {
    use Destructor;

    public $a;

    public static function make(): void {
        $o = new self;
        $o->a = 1;
    }
}

trait Constructor {
    public function __construct() {
        echo __METHOD__, PHP_EOL;
    }
}

trait Destructor {
    public function __destruct() {
        echo __METHOD__, PHP_EOL;
    }
}

WithConstructor::make();
WithDestructor::make();
?>
--EXPECT--
Constructor::__construct
Destructor::__destruct
