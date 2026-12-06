--TEST--
Openssl\EncapsulationResult cannot be constructed, cloned or modified by userland, but can be serialized
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30000000) die("skip Requires OpenSSL >= 3.0");
?>
--FILE--
<?php

try {
    new Openssl\EncapsulationResult();
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}

$class = new ReflectionClass('Openssl\EncapsulationResult');
var_dump($class->isFinal(), $class->isReadOnly());
try {
    $class->newInstanceWithoutConstructor();
} catch (ReflectionException $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}

$key = openssl_pkey_new(['private_key_type' => OPENSSL_KEYTYPE_RSA, 'private_key_bits' => 2048]);
$result = openssl_pkey_encapsulate($key);

try {
    clone $result;
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}
$copy = unserialize(serialize($result));
var_dump($copy instanceof Openssl\EncapsulationResult);
var_dump($copy->ciphertext === $result->ciphertext);
var_dump($copy->sharedSecret === $result->sharedSecret);
try {
    $result->ciphertext = 'x';
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}
try {
    $result->other = 'x';
} catch (Error $e) {
    echo get_class($e), ": ", $e->getMessage(), "\n";
}

?>
--EXPECT--
Error: Cannot directly construct Openssl\EncapsulationResult, use openssl_pkey_encapsulate() instead
bool(true)
bool(true)
ReflectionException: Class Openssl\EncapsulationResult is an internal class marked as final that cannot be instantiated without invoking its constructor
Error: Trying to clone an uncloneable object of class Openssl\EncapsulationResult
bool(true)
bool(true)
bool(true)
Error: Cannot modify readonly property Openssl\EncapsulationResult::$ciphertext
Error: Cannot create dynamic property Openssl\EncapsulationResult::$other
