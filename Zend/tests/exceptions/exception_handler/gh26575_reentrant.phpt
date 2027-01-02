--TEST--
GH-26575: restore_exception_handler() restores stacked handler before destroying previous handler
--FILE--
<?php
class Reentrant {
    public function __destruct() {
        var_dump(get_exception_handler() === 'outer_handler');
        set_exception_handler('inner_replacement');
        var_dump(get_exception_handler() === 'inner_replacement');
    }
}

function outer_handler(Throwable $e): void {
    echo "outer: ", $e->getMessage(), "\n";
}

function inner_replacement(Throwable $e): void {
    echo "replacement: ", $e->getMessage(), "\n";
}

set_exception_handler('outer_handler');
$obj = new Reentrant();
$handler = function (Throwable $e) use ($obj): void {};
set_exception_handler($handler);
unset($handler, $obj);

restore_exception_handler();
var_dump(get_exception_handler() === 'inner_replacement');
restore_exception_handler();
var_dump(get_exception_handler() === 'outer_handler');
restore_exception_handler();
var_dump(get_exception_handler() === null);
?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
bool(true)
