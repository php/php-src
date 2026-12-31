--TEST--
PKCS#11 URI: keys and certificates of a token can be used by openssl functions
--EXTENSIONS--
openssl
--SKIPIF--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::skipIfNotSupported();
?>
--FILE--
<?php
/* Copyright Vincent Jardin 2021 - 2026 vjardin@free.fr */

require __DIR__ . '/CertificateGenerator.inc';
require __DIR__ . '/Pkcs11Token.inc';

$token = new Pkcs11Token('pkcs11_uri_functions');

$rsaFile = __DIR__ . '/pkcs11_uri_functions_rsa.pem.tmp';
$generator = new CertificateGenerator();
$generator->saveNewCertAsFileWithKey('pkcs11-rsa', $rsaFile);
$token->importKey($rsaFile, 'rsa', 'A1');
$token->importCertificate($rsaFile, 'rsa', 'A1');
$token->importCertificate($rsaFile, 'cert only', 'A2');

$ecFile = __DIR__ . '/pkcs11_uri_functions_ec.pem.tmp';
openssl_pkey_export('file://' . __DIR__ . '/private_ec.key', $ecKey);
file_put_contents($ecFile, $ecKey);
$token->importKey($ecFile, 'ec', 'A3');

$code = <<<'CODE'
<?php
$rsa = 'pkcs11:token=PHP%20token;object=rsa';
$rsaPin = "$rsa?pin-value=1234";
$rsaFile = 'file://' . dirname(__DIR__) . '/pkcs11_uri_functions_rsa.pem.tmp';
$ec = 'pkcs11:token=PHP%20token;object=ec';
$ecPin = "$ec?pin-value=1234";
$ecFile = 'file://' . dirname(__DIR__) . '/private_ec.key';

echo 'libctx: ', ini_get('openssl.libctx'), "\n";

echo "Certificate\n";
$cert = openssl_x509_read($rsa);
var_dump($cert instanceof OpenSSLCertificate);
var_dump(openssl_x509_parse($rsa)['subject']['CN']);
var_dump(openssl_x509_fingerprint($rsa) === openssl_x509_fingerprint($rsaFile));

echo "Public key\n";
$public = openssl_pkey_get_public($rsa);
var_dump($public instanceof OpenSSLAsymmetricKey);
$expected = openssl_pkey_get_details(openssl_pkey_get_private($rsaFile))['key'];
var_dump(openssl_pkey_get_details($public)['key'] === $expected);
$public = openssl_pkey_get_public('pkcs11:token=PHP%20token;object=cert%20only');
var_dump(openssl_pkey_get_details($public)['key'] === $expected);
var_dump(openssl_error_string());

echo "Private key\n";
$private = openssl_pkey_get_private($rsaPin);
var_dump($private instanceof OpenSSLAsymmetricKey);
var_dump(openssl_pkey_get_details($private)['bits']);
var_dump(openssl_x509_check_private_key($rsa, $rsaPin));
var_dump(openssl_x509_check_private_key($rsaFile, $private));
var_dump(openssl_pkey_export($private, $output));

echo "Signature\n";
var_dump(openssl_sign('data', $signature, $rsaPin, OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('data', $signature, $rsaFile, OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('data', $signature, $rsa, OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('other data', $signature, $rsa, OPENSSL_ALGO_SHA256));
var_dump(openssl_sign('data', $signature, openssl_pkey_get_private($ecPin), OPENSSL_ALGO_SHA256));
var_dump(openssl_verify('data', $signature, $ec, OPENSSL_ALGO_SHA256));
$ecPublic = openssl_pkey_get_details(openssl_pkey_get_private($ecFile))['key'];
var_dump(openssl_verify('data', $signature, $ecPublic, OPENSSL_ALGO_SHA256));

echo "Encryption\n";
var_dump(openssl_public_encrypt('secret', $encrypted, $rsa));
var_dump(openssl_private_decrypt($encrypted, $decrypted, $rsaPin), $decrypted);
var_dump(openssl_private_encrypt('secret', $encrypted, $private));
var_dump(openssl_public_decrypt($encrypted, $decrypted, $rsaFile), $decrypted);
var_dump(openssl_seal('sealed', $sealed, $keys, [$rsa], 'aes-256-cbc', $iv));
var_dump(openssl_open($sealed, $opened, $keys[0], $rsaPin, 'aes-256-cbc', $iv), $opened);

echo "Certificate signing request\n";
$options = ['digest_alg' => 'sha256'];
$csr = openssl_csr_new(['commonName' => 'pkcs11-csr'], $private, $options);
var_dump(openssl_pkey_get_details(openssl_csr_get_public_key($csr))['key'] === $expected);
openssl_csr_export($csr, $pem);
$signed = openssl_csr_sign($pem, $rsa, $rsaPin, 1, $options);
var_dump(openssl_x509_verify($signed, $rsa));

echo "PKCS#7 and CMS\n";
$plain = dirname(__DIR__) . '/plain.txt';
var_dump(openssl_pkcs7_sign($plain, __DIR__ . '/signed', $rsa, $rsaPin, []));
var_dump(openssl_pkcs7_verify(__DIR__ . '/signed', PKCS7_NOVERIFY));
var_dump(openssl_cms_sign($plain, __DIR__ . '/signed', $rsa, $rsaPin, []));
var_dump(openssl_cms_verify(__DIR__ . '/signed', OPENSSL_CMS_NOVERIFY));
CODE;

$token->run($code, '-d openssl.libctx=custom');
echo "\n";
$token->run($code, '-d openssl.libctx=default');
?>
--CLEAN--
<?php
require __DIR__ . '/Pkcs11Token.inc';
Pkcs11Token::clean('pkcs11_uri_functions');
@unlink(__DIR__ . '/pkcs11_uri_functions_rsa.pem.tmp');
@unlink(__DIR__ . '/pkcs11_uri_functions_ec.pem.tmp');
?>
--EXPECT--
libctx: custom
Certificate
bool(true)
string(10) "pkcs11-rsa"
bool(true)
Public key
bool(true)
bool(true)
bool(true)
bool(false)
Private key
bool(true)
int(2048)
bool(true)
bool(true)
bool(false)
Signature
bool(true)
int(1)
int(1)
int(0)
bool(true)
int(1)
int(1)
Encryption
bool(true)
bool(true)
string(6) "secret"
bool(true)
bool(true)
string(6) "secret"
int(16)
bool(true)
string(6) "sealed"
Certificate signing request
bool(true)
int(1)
PKCS#7 and CMS
bool(true)
bool(true)
bool(true)
bool(true)

libctx: default
Certificate
bool(true)
string(10) "pkcs11-rsa"
bool(true)
Public key
bool(true)
bool(true)
bool(true)
bool(false)
Private key
bool(true)
int(2048)
bool(true)
bool(true)
bool(false)
Signature
bool(true)
int(1)
int(1)
int(0)
bool(true)
int(1)
int(1)
Encryption
bool(true)
bool(true)
string(6) "secret"
bool(true)
bool(true)
string(6) "secret"
int(16)
bool(true)
string(6) "sealed"
Certificate signing request
bool(true)
int(1)
PKCS#7 and CMS
bool(true)
bool(true)
bool(true)
bool(true)
