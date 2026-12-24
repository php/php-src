--TEST--
Lazy objects: serialize() of a proxy that is reset while its properties are serialized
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

class Resetter
{
    public function __construct(private Closure $reset) {}

    public function __serialize(): array
    {
        ($this->reset)();
        return [];
    }
}

class Sleeper
{
    public $first;
    public $second;
    public $third;

    public function __sleep(): array
    {
        return ['missing', 'second', 'third'];
    }
}

// A nested __serialize() resets the proxy
$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        return filled(Plain::class, new Resetter(fn() => reset_proxy($proxy)));
    });
echo serialize($proxy), "\n";

// The error handler of the __sleep() warning resets the proxy
$proxy = new ReflectionClass(Sleeper::class)->newLazyProxy(
    function ($proxy) {
        set_error_handler(function () use ($proxy) {
            reset_proxy($proxy);
            return true;
        });
        return filled(Sleeper::class, 'fff');
    });
echo serialize($proxy), "\n";

?>
--EXPECT--
O:5:"Plain":3:{s:5:"first";O:8:"Resetter":0:{}s:6:"second";s:3:"sss";s:5:"third";a:1:{i:0;s:3:"ttt";}}
O:7:"Sleeper":2:{s:6:"second";s:3:"sss";s:5:"third";a:1:{i:0;s:3:"ttt";}}
