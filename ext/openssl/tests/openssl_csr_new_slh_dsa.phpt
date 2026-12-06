--TEST--
openssl_csr_new() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$dn = [
    "countryName" => "BR",
    "stateOrProvinceName" => "Rio Grande do Sul",
    "localityName" => "Porto Alegre",
    "commonName" => "Henrique do N. Angelo",
    "emailAddress" => "hnangelo@php.net"
];
$args = [
    "private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F,
    "config" => __DIR__ . "/openssl.cnf",
    "digest_alg" => "null",
];

echo "Key generation\n";
$keyGenerate = null;
$csr = openssl_csr_new($dn, $keyGenerate, $args);
var_dump($csr);
var_dump($keyGenerate);
$d = openssl_pkey_get_details($keyGenerate);
var_dump($d["type"] === OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F);
var_dump(isset($d["slh_dsa_sha2_128f"]["priv_key"]));
$csrKey = openssl_pkey_get_details(openssl_csr_get_public_key($csr));
var_dump($csrKey["key"] === $d["key"]);
var_dump(openssl_csr_get_subject($csr)["CN"]);

echo "Existing key\n";
$key = openssl_pkey_get_private("file://" . __DIR__ . "/private_slh_dsa_sha2_128s.key");
$csr = openssl_csr_new($dn, $key, $args);
var_dump($csr);
$csrKey = openssl_pkey_get_details(openssl_csr_get_public_key($csr));
var_dump($csrKey["type"] === OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S);
var_dump($csrKey["key"] === file_get_contents(__DIR__ . "/public_slh_dsa_sha2_128s.key"));
var_dump(openssl_csr_export($csr, $csrPem));
var_dump(str_starts_with($csrPem, "-----BEGIN CERTIFICATE REQUEST-----"));
var_dump(openssl_csr_get_subject($csrPem)["CN"]);
?>
--EXPECTF--
Key generation
object(OpenSSLCertificateSigningRequest)#%d (0) {
}
object(OpenSSLAsymmetricKey)#%d (0) {
}
bool(true)
bool(true)
bool(true)
string(21) "Henrique do N. Angelo"
Existing key
object(OpenSSLCertificateSigningRequest)#%d (0) {
}
bool(true)
bool(true)
bool(true)
bool(true)
string(21) "Henrique do N. Angelo"
