--TEST--
Lazy objects: json_encode() of a proxy that is reset while its properties are encoded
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
    public $first;
    public $second;
    public $third;
    public $hooked { get => 'hooked'; }
}

class Resetter implements JsonSerializable
{
    public function __construct(private Closure $reset, private bool $throw = false) {}

    public function jsonSerialize(): mixed
    {
        ($this->reset)();
        if ($this->throw) {
            throw new Exception('thrown after reset');
        }
        return 1;
    }
}

foreach ([Plain::class, Hooked::class] as $class) {
    $proxy = new ReflectionClass($class)->newLazyProxy(
        function ($proxy) use ($class) {
            return filled($class, new Resetter(fn() => reset_proxy($proxy)));
        });
    echo json_encode($proxy), "\n";
}

// The real instance is itself turned into a proxy of a second instance
$inner = new Plain;
$outer = new ReflectionClass(Plain::class)->newLazyProxy(fn() => $inner);
new ReflectionClass(Plain::class)->initializeLazyObject($outer);
new ReflectionClass(Plain::class)->resetAsLazyProxy($inner,
    fn() => filled(Plain::class, new Resetter(fn() => reset_proxy($inner))));
echo json_encode($outer), "\n";

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        return filled(Plain::class, new Resetter(fn() => reset_proxy($proxy), true));
    });
try {
    json_encode($proxy);
} catch (Exception $e) {
    echo $e::class, ': ', $e->getMessage(), "\n";
}

?>
--EXPECT--
{"first":1,"second":"sss","third":["ttt"]}
{"first":1,"second":"sss","third":["ttt"],"hooked":"hooked"}
{"first":1,"second":"sss","third":["ttt"]}
Exception: thrown after reset
