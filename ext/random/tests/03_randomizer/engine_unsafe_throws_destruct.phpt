--TEST--
Random: Randomizer: Engines throwing an exception after generate() are gracefully handled
--FILE--
<?php

use Random\Engine;
use Random\Randomizer;

final class ThrowingDestructor
{
    public function __destruct()
    {
        throw new Exception('destructor');
    }
}

final class ThrowingEngine implements Engine
{
    public function generate(): string
    {
        $x = new ThrowingDestructor();

        return str_repeat("x", random_int(2, 2));
    }
} 

$randomizer = new Randomizer(new ThrowingEngine());

var_dump($randomizer->getBytes(1));

?>
--EXPECTF--
Fatal error: Uncaught Exception: destructor in %s:%d
Stack trace:
#0 [internal function]: ThrowingDestructor->__destruct()
#1 %s(%d): Random\Randomizer->getBytes(1)
#2 {main}
  thrown in %s on line %d
