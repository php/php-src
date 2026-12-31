--TEST--
PKCS#11 URI: PIN is never asked for and it can be set by the URI or the passphrase
--EXTENSIONS--
openssl
--SKIPIF--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::skipIfNotSupported();
?>
--STDIN--
1234
--FILE--
<?php
/* Copyright Vincent Jardin 2026 vjardin@free.fr */

require __DIR__ . '/CertificateGenerator.inc';
require __DIR__ . '/Pkcs11Token.inc';

$token = new Pkcs11Token('pkcs11_uri_pin');

$file = __DIR__ . '/pkcs11_uri_pin.pem.tmp';
$generator = new CertificateGenerator();
$generator->saveNewCertAsFileWithKey('pkcs11-pin', $file);
$token->importKey($file, 'key', 'A1');

/* The token stays logged in until the end of the process, so the valid PIN has to be the last. */
$token->run(<<<'CODE'
<?php
$uri = 'pkcs11:token=PHP%20token;object=key';

echo "No PIN\n";
var_dump(openssl_pkey_get_private($uri));
var_dump(openssl_pkey_get_private($uri, ''));
var_dump(openssl_pkey_get_private($uri, null));
var_dump(openssl_pkey_get_private([$uri, '']));
var_dump(openssl_pkey_get_private($uri, str_repeat('1234', 1000)));
var_dump(@openssl_sign('data', $signature, $uri, OPENSSL_ALGO_SHA256));

echo "Wrong PIN\n";
var_dump(openssl_pkey_get_private($uri, '4321'));

echo "Nothing was read from the standard input\n";
var_dump(fgets(STDIN));
CODE);

$tests = [
    'PIN in the passphrase argument' => 'openssl_pkey_get_private($uri, "1234")',
    'PIN in the key array' => 'openssl_pkey_get_private([$uri, "1234"])',
    'PIN in the URI' => 'openssl_pkey_get_private("$uri?pin-value=1234")',
    'Percent-encoded PIN in the URI' => 'openssl_pkey_get_private("$uri?pin-value=%31%32%33%34")',
    'PIN in a file' => 'openssl_pkey_get_private("$uri?pin-source=file:" . __DIR__ . "/pin")',
];
file_put_contents(__DIR__ . '/pkcs11_uri_pin.tmp/pin', '1234');
foreach ($tests as $name => $test) {
    echo $name, "\n";
    $token->run(<<<CODE
<?php
\$uri = 'pkcs11:token=PHP%20token;object=key';
\$key = $test;
var_dump(\$key instanceof OpenSSLAsymmetricKey);
var_dump(openssl_sign('data', \$signature, \$key, OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('data', \$signature, \$uri, OPENSSL_ALGO_SHA256));
var_dump(openssl_error_string());
CODE);
}
?>
--CLEAN--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::clean('pkcs11_uri_pin');
@unlink(__DIR__ . '/pkcs11_uri_pin.pem.tmp');
?>
--EXPECT--
No PIN
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
bool(false)
Wrong PIN
bool(false)
Nothing was read from the standard input
string(5) "1234
"
PIN in the passphrase argument
bool(true)
bool(true)
int(1)
bool(false)
PIN in the key array
bool(true)
bool(true)
int(1)
bool(false)
PIN in the URI
bool(true)
bool(true)
int(1)
bool(false)
Percent-encoded PIN in the URI
bool(true)
bool(true)
int(1)
bool(false)
PIN in a file
bool(true)
bool(true)
int(1)
bool(false)
