--TEST--
Failed argument binding precedes parameter deprecation and throwing handlers stop execution
--FILE--
<?php
class Fail {
    public function __construct() { throw new Exception('default'); }
}
$f = static function ($first = new Fail, #[Deprecated] $old = null, ...$extra) { echo "entered\n"; };
set_error_handler(static function () { throw new Exception('deprecated'); });
try {
    $f(old: null);
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}
$arg = new stdClass;
$weak = WeakReference::create($arg);
try {
    $f(1, null, extra: $arg);
} catch (Exception $e) {
    echo $e->getMessage(), "\n";
}
unset($arg);
var_dump($weak->get());
?>
--EXPECT--
default
deprecated
NULL
