--TEST--
openssl_csr_sign() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$dn = ["commonName" => "SLH-DSA test"];
$args = ["config" => __DIR__ . "/openssl.cnf", "digest_alg" => "null"];

$caKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F]);
$caPubKey = openssl_pkey_get_details($caKey)["key"];
$key = openssl_pkey_get_private("file://" . __DIR__ . "/private_slh_dsa_sha2_128s.key");
$otherKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F]);

echo "Self signed\n";
$caCsr = openssl_csr_new(["commonName" => "SLH-DSA CA"], $caKey, $args);
$caCert = openssl_csr_sign($caCsr, null, $caKey, 365, $args);
var_dump($caCert);
var_dump(openssl_x509_check_private_key($caCert, $caKey));
var_dump(openssl_x509_check_private_key($caCert, $otherKey));
var_dump(openssl_x509_verify($caCert, $caPubKey));
var_dump(openssl_x509_verify($caCert, openssl_pkey_get_details($otherKey)["key"]));
$parsed = openssl_x509_parse($caCert);
var_dump($parsed["subject"]["CN"]);
var_dump($parsed["signatureTypeLN"]);

echo "Signed by CA\n";
$csr = openssl_csr_new($dn, $key, $args);
$cert = openssl_csr_sign($csr, $caCert, $caKey, 365, $args);
var_dump($cert);
var_dump(openssl_x509_check_private_key($cert, $key));
var_dump(openssl_x509_check_private_key($cert, $caKey));
var_dump(openssl_x509_verify($cert, $caPubKey));
var_dump(openssl_x509_verify($cert, openssl_pkey_get_details($otherKey)["key"]));
$parsed = openssl_x509_parse($cert);
var_dump($parsed["subject"]["CN"]);
var_dump($parsed["issuer"]["CN"]);
var_dump($parsed["signatureTypeLN"]);
$certKey = openssl_pkey_get_details(openssl_pkey_get_public($cert));
var_dump($certKey["type"] === OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S);
var_dump($certKey["key"] === file_get_contents(__DIR__ . "/public_slh_dsa_sha2_128s.key"));

echo "Export and import\n";
var_dump(openssl_x509_export($cert, $certPem));
var_dump(openssl_x509_verify($certPem, $caPubKey));
?>
--EXPECTF--
Self signed
object(OpenSSLCertificate)#%d (0) {
}
bool(true)
bool(false)
int(1)
int(0)
string(10) "SLH-DSA CA"
string(17) "SLH-DSA-SHA2-128f"
Signed by CA
object(OpenSSLCertificate)#%d (0) {
}
bool(true)
bool(false)
int(1)
int(0)
string(12) "SLH-DSA test"
string(10) "SLH-DSA CA"
string(17) "SLH-DSA-SHA2-128f"
bool(true)
bool(true)
Export and import
bool(true)
int(1)
