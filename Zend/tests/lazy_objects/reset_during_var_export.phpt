--TEST--
Lazy objects: var_export() of a proxy that is reset while its properties are exported
--FILE--
<?php

class Plain
{
    public $first;
    public $second;
    public $third;
}

function reset_proxy(object $object)
{
    global $fill;

    $class = $object::class;
    if (new ReflectionClass($class)->isUninitializedLazyObject($object)) {
        return;
    }
    new ReflectionClass($class)->resetAsLazyProxy($object, fn() => new $class);

    // Reuse the memory of the released instance
    for ($i = 0; $i < 100; $i++) {
        $fill[] = new $class;
    }
}

function filled(string $class, $first): object
{
    $object = new $class;
    $object->first = $first;
    $object->second = 'sss';
    $object->third = ['ttt'];
    return $object;
}

class Hooked
{
    public $trigger { get { reset_proxy($GLOBALS['proxy']); return 1; } }
    public $second;
    public $third;
}

// The error handler of the recursion warning resets the proxy
$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        set_error_handler(function () use ($proxy) {
            reset_proxy($proxy);
            return true;
        });
        $recursive = new stdClass;
        $recursive->self = $recursive;
        return filled(Plain::class, $recursive);
    });
var_export($proxy);
echo "\n";
restore_error_handler();

// A property hook resets the proxy
$proxy = new ReflectionClass(Hooked::class)->newLazyProxy(
    function ($proxy) {
        $object = new Hooked;
        $object->second = 'sss';
        $object->third = ['ttt'];
        return $object;
    });
var_export($proxy);
echo "\n";

?>
--EXPECT--
\Plain::__set_state(array(
   'first' => 
  (object) array(
     'self' => NULL,
  ),
   'second' => 'sss',
   'third' => 
  array (
    0 => 'ttt',
  ),
))
\Hooked::__set_state(array(
   'trigger' => 1,
   'second' => 'sss',
   'third' => 
  array (
    0 => 'ttt',
  ),
))
