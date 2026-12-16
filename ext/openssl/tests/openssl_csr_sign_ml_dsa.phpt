--TEST--
openssl_csr_sign() ML-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_ML_DSA_65")) die("skip ML-DSA not available");
?>
--FILE--
<?php
$dn = ["commonName" => "ML-DSA test"];
$args = ["config" => __DIR__ . "/openssl.cnf", "digest_alg" => "null"];

$caKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_ML_DSA_65]);
$caPubKey = openssl_pkey_get_details($caKey)["key"];
$key = openssl_pkey_get_private("file://" . __DIR__ . "/private_ml_dsa_65.key");
$otherKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_ML_DSA_65]);

echo "Self signed\n";
$caCsr = openssl_csr_new(["commonName" => "ML-DSA CA"], $caKey, $args);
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
var_dump($certKey["type"] === OPENSSL_KEYTYPE_ML_DSA_65);
var_dump($certKey["key"] === file_get_contents(__DIR__ . "/public_ml_dsa_65.key"));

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
string(9) "ML-DSA CA"
string(9) "ML-DSA-65"
Signed by CA
object(OpenSSLCertificate)#%d (0) {
}
bool(true)
bool(false)
int(1)
int(0)
string(11) "ML-DSA test"
string(9) "ML-DSA CA"
string(9) "ML-DSA-65"
bool(true)
bool(true)
Export and import
bool(true)
int(1)
