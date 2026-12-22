--TEST--
GH-25922: UAF in zend_weakmap_get_properties_for() after bailout in zend_weakmap_free_obj()
--FILE--
<?php
class V {
    public function __destruct() {
        trigger_error("x", E_USER_ERROR);
    }
}
$GLOBALS['wm'] = new WeakMap;
$k1 = new stdClass;
$GLOBALS['wm'][$k1] = new stdClass;
$k2 = new stdClass;
$GLOBALS['wm'][$k2] = new V;
register_shutdown_function(function () {
    var_dump($GLOBALS['wm']);
});
settype($GLOBALS['wm'], "array");
echo "unreachable\n";
?>
--EXPECTF--
Deprecated: Passing E_USER_ERROR to trigger_error() is deprecated since 8.4, throw an exception or call exit with a string message instead in %s on line %d

Fatal error: x in %s on line %d
object(WeakMap)#1 (0) {
}
