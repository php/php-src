--TEST--
PKCS#11 URI: errors that do not depend on a token
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (OPENSSL_VERSION_NUMBER < 0x30000000) die('skip OpenSSL 3.0 or later is required');
?>
--ENV--
OPENSSL_CONF={PWD}/openssl.cnf
--FILE--
<?php
/* Copyright Vincent Jardin 2026 vjardin@free.fr */

function connect(array $options): void
{
    global $context;

    $context = stream_context_create(['ssl' => $options]);
    unset($options); /* so that a replaced option is freed */
    $server = stream_socket_server('tcp://127.0.0.1:0');
    $client = stream_socket_client(
        'tcp://' . stream_socket_get_name($server, false), context: $context
    );
    try {
        var_dump(stream_socket_enable_crypto($client, true, STREAM_CRYPTO_METHOD_TLS_CLIENT));
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}

/* An option that replaces the certificate when it is converted to a string */
class CertificateChanger
{
    public function __construct(private ?string $value = null) {}

    public function __toString(): string
    {
        global $context;

        stream_context_set_options($context, ['ssl' => ['local_cert' => 'changed']]);

        return $this->value ?? throw new Exception('No value');
    }
}

$uri = 'pkcs11:object=key?pin-value=1234';
$certFile = __DIR__ . '/sni_server.pem';

echo "No provider\n";
while (openssl_error_string());
var_dump(openssl_pkey_get_private($uri));
while ($error = openssl_error_string()) {
    $lastError = $error;
}
var_dump($lastError);
var_dump(openssl_pkey_get_public($uri));
var_dump(openssl_x509_read($uri));
connect(['local_cert' => $uri]);
connect(['local_cert' => $certFile, 'local_pk' => $uri]);

echo "\nNull byte\n";
$functions = ['openssl_pkey_get_private', 'openssl_pkey_get_public', 'openssl_x509_read'];
foreach ($functions as $function) {
    try {
        $function("pkcs11:object=key\0");
    } catch (Throwable $e) {
        echo $e::class, ': ', $e->getMessage(), "\n";
    }
}
connect(['local_cert' => "pkcs11:object=key\0"]);

echo "\nCertificate that is replaced while it is used\n";
connect(['local_cert' => 'pkcs11:object=' . getmypid(), 'passphrase' => new CertificateChanger('1234')]);
connect(['local_cert' => 'pkcs11:object=' . getmypid(), 'passphrase' => new CertificateChanger()]);
connect(['local_cert' => realpath($certFile), 'local_pk' => new CertificateChanger()]);

echo "\nopen_basedir\n";
ini_set('open_basedir', __DIR__);
var_dump(openssl_pkey_get_private($uri));
var_dump(openssl_pkey_get_private('pkcs11:object=key?pin-source=file:pin'));
var_dump(openssl_x509_read('pkcs11:/../cert.crt'));
connect(['local_cert' => $certFile, 'local_pk' => 'pkcs11:object=key?pin-source=pin']);
?>
--EXPECTF--
No provider
bool(false)
string(42) "error:1608010C:STORE routines::unsupported"
bool(false)

Warning: openssl_x509_read(): X.509 Certificate cannot be retrieved in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): Unable to set local cert from PKCS#11 URI in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): Unable to set private key from PKCS#11 URI in %s on line %d
bool(false)

Null byte
ValueError: openssl_pkey_get_private(): Argument #1 ($private_key) must not contain any null bytes
ValueError: openssl_pkey_get_public(): Argument #1 ($public_key) must not contain any null bytes

Warning: openssl_x509_read(): X.509 Certificate cannot be retrieved in %s on line %d
ValueError: openssl_x509_read(): Argument #1 ($certificate) must not contain any null bytes

Warning: stream_socket_enable_crypto(): PKCS#11 URI must not contain any null bytes in %s on line %d

Warning: stream_socket_enable_crypto(): Unable to set local cert from PKCS#11 URI in %s on line %d
bool(false)

Certificate that is replaced while it is used

Warning: stream_socket_enable_crypto(): Unable to set local cert from PKCS#11 URI in %s on line %d
bool(false)
Exception: No value
Exception: No value

open_basedir
bool(false)

Warning: openssl_pkey_get_private(): PKCS#11 URI must not contain "/" or "pin-source" if open_basedir is in effect in %s on line %d
bool(false)

Warning: openssl_x509_read(): PKCS#11 URI must not contain "/" or "pin-source" if open_basedir is in effect in %s on line %d

Warning: openssl_x509_read(): X.509 Certificate cannot be retrieved in %s on line %d
bool(false)

Warning: stream_socket_enable_crypto(): PKCS#11 URI must not contain "/" or "pin-source" if open_basedir is in effect in %s on line %d

Warning: stream_socket_enable_crypto(): Unable to set private key from PKCS#11 URI in %s on line %d
bool(false)
