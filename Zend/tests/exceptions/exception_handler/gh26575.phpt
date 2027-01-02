--TEST--
GH-26575: restore_exception_handler() must detach handler before destroying it
--FILE--
<?php
class Victim {
    public string $marker = 'ALIVE';
}

class Bail {
    public function __destruct() {
        eval('class GH26575Dup {} class GH26575Dup {}');
    }
}

$victim = new Victim();
$bail = new Bail();
$handler = function ($e) use ($victim, $bail) {
    echo "stale exception handler fired: ", $victim->marker, "\n";
};
set_exception_handler($handler);
unset($handler, $victim, $bail);

register_shutdown_function(function () {
    echo "shutdown: throwing an uncaught exception\n";
    throw new Exception('trigger');
});

restore_exception_handler();
echo "not reached\n";
?>
--EXPECTF--
Fatal error: Cannot redeclare class GH26575Dup (previously declared in %s(%d) : eval()'d code:1) in %s(%d) : eval()'d code on line 1
shutdown: throwing an uncaught exception

Fatal error: Uncaught Exception: trigger in %s:%d
Stack trace:
#0 [internal function]: {closure:%s:%d}()
#1 {main}
  thrown in %s on line %d
