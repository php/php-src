--TEST--
socket_set_option() array options from a lazy proxy that is reset while the values are read
--EXTENSIONS--
sockets
--SKIPIF--
<?php
if (!defined('IPPROTO_IP') || !defined('MCAST_JOIN_GROUP')) {
    die('skip no multicast support');
}
?>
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

class Group implements Stringable
{
    public function __construct(private Closure $reset) {}

    public function __toString(): string
    {
        ($this->reset)();
        return '224.0.0.251';
    }
}

// group and interface are dynamic properties: php_get_address_from_array() does
// not deindirect a declared property (pre-existing, unrelated)
#[AllowDynamicProperties]
class Options
{
    public $declared = 1;
}

$proxy = new ReflectionClass(Options::class)->newLazyProxy(
    function ($proxy) {
        $options = new Options;
        $options->group = new Group(fn() => reset_proxy($proxy));
        $options->interface = 0;
        return $options;
    });
$walked = $proxy;
$socket = socket_create(AF_INET, SOCK_DGRAM, SOL_UDP);
var_dump(is_bool(@socket_set_option($socket, IPPROTO_IP, MCAST_JOIN_GROUP, $proxy)));
var_dump(new ReflectionClass(Options::class)->isUninitializedLazyObject($walked));

// SO_LINGER: the error handler of the int conversion warning resets the proxy
class Linger
{
    public $l_onoff;
    public $l_linger;
}

$proxy = new ReflectionClass(Linger::class)->newLazyProxy(
    function ($proxy) {
        set_error_handler(function ($errno, $message) use ($proxy) {
            if ($errno === E_WARNING) {
                reset_proxy($proxy);
            }
            return true;
        });
        $options = new Linger;
        $options->l_onoff = new stdClass;
        $options->l_linger = 5;
        return $options;
    });
new ReflectionClass(Linger::class)->initializeLazyObject($proxy);
$walked = $proxy;
$socket = socket_create(AF_INET, SOCK_STREAM, SOL_TCP);
var_dump(socket_set_option($socket, SOL_SOCKET, SO_LINGER, $proxy));
var_dump(new ReflectionClass(Linger::class)->isUninitializedLazyObject($walked));

?>
--EXPECT--
bool(true)
bool(true)
bool(true)
bool(true)
