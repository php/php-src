--TEST--
GH-25681: UAF/double-free on re-entrant unregister_tick_function() during RSHUTDOWN
--FILE--
<?php
class T {
    public function tick() {}
    public function __destruct() {
        unregister_tick_function([$this, 'tick']);
    }
}
ob_start(function () {
    $t = new T;
    register_tick_function([$t, 'tick']);
    return "DONE\n";
});
echo "end of script\n";
?>
--EXPECT--
DONE
