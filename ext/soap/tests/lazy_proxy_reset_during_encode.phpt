--TEST--
Lazy objects: SOAP encoding of a proxy that is reset by a nested initializer during the walk
--EXTENSIONS--
soap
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

$proxy = new ReflectionClass(Plain::class)->newLazyProxy(
    function ($proxy) {
        $ghost = new ReflectionClass(Plain::class)->newLazyGhost(
            function ($ghost) use ($proxy) {
                reset_proxy($proxy);
                $ghost->first = 1;
                $ghost->second = 2;
                $ghost->third = 3;
            });
        return filled(Plain::class, $ghost);
    });

function f()
{
    return $GLOBALS['proxy'];
}

$server = new SoapServer(null, ['uri' => 'urn:test']);
$server->addFunction('f');
$server->handle('<?xml version="1.0"?>'
    . '<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="urn:test">'
    . '<SOAP-ENV:Body><ns1:f/></SOAP-ENV:Body></SOAP-ENV:Envelope>');
echo "\n";
var_dump(new ReflectionClass(Plain::class)->isUninitializedLazyObject($proxy));

?>
--EXPECT--
<?xml version="1.0" encoding="UTF-8"?>
<SOAP-ENV:Envelope xmlns:SOAP-ENV="http://schemas.xmlsoap.org/soap/envelope/" xmlns:ns1="urn:test" xmlns:xsd="http://www.w3.org/2001/XMLSchema" xmlns:xsi="http://www.w3.org/2001/XMLSchema-instance" xmlns:SOAP-ENC="http://schemas.xmlsoap.org/soap/encoding/" SOAP-ENV:encodingStyle="http://schemas.xmlsoap.org/soap/encoding/"><SOAP-ENV:Body><ns1:fResponse><return xsi:type="SOAP-ENC:Struct"><first xsi:type="SOAP-ENC:Struct"><first xsi:type="xsd:int">1</first><second xsi:type="xsd:int">2</second><third xsi:type="xsd:int">3</third></first><second xsi:type="xsd:string">sss</second><third SOAP-ENC:arrayType="xsd:string[1]" xsi:type="SOAP-ENC:Array"><item xsi:type="xsd:string">ttt</item></third></return></ns1:fResponse></SOAP-ENV:Body></SOAP-ENV:Envelope>

bool(true)
