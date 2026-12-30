--TEST--
Attempt to destruct pending exception
--FILE--
<?php

class DtorException extends Exception {
    public function __destruct() {
        echo __METHOD__, "\n";
    }
}

function gen(Exception $previous) {
    /* Thrown by the implicit rewind() in Generator::throw(). The only
     * reference to this exception is EG(exception). */
    throw new DtorException("thrown during init", 0, $previous);
    yield;
}

$e = new Exception("thrown into generator");
$gen = gen($e);

/* The generator is closed after the failed initialization, so $e is thrown in
 * the current context while DtorException is pending. Chaining DtorException
 * as previous of $e would create a cycle, so it is released instead, while it
 * is still the pending exception. */
$gen->throw($e);

?>
--EXPECTF--
Warning: Uncaught Exception: thrown into generator in %s:%d
Stack trace:
#0 {main}

Next DtorException: thrown during init in %s:%d
Stack trace:
#0 [internal function]: gen(Object(Exception))
#1 %s(%d): Generator->throw(Object(Exception))
#2 {main}
  thrown in %s on line %d

Fatal error: Attempt to destruct pending exception in Unknown on line 0
