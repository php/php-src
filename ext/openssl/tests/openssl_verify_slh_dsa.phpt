--TEST--
openssl_verify() SLH-DSA keys
--EXTENSIONS--
openssl
--SKIPIF--
<?php
if (!defined("OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S")) die("skip SLH-DSA not available");
?>
--FILE--
<?php
$data = file_get_contents(__DIR__ . "/pq_signature_data.txt");
$signature = base64_decode(file_get_contents(__DIR__ . "/slh_dsa_sha2_128s.sig"));
$pubFile = "file://" . __DIR__ . "/public_slh_dsa_sha2_128s.key";

echo "Signature created by openssl pkeyutl\n";
var_dump(openssl_verify($data, $signature, $pubFile, 0));
var_dump(openssl_verify($data . "x", $signature, $pubFile, 0));
$invalidSignature = $signature;
$invalidSignature[10] = $invalidSignature[10] ^ "\x01";
var_dump(openssl_verify($data, $invalidSignature, $pubFile, 0));
var_dump(openssl_verify($data, substr($signature, 1), $pubFile, 0));
var_dump(openssl_verify($data, "", $pubFile, 0));

echo "Explicit digest\n";
var_dump(openssl_verify($data, $signature, $pubFile, "sha256"));

echo "Public key created from raw key data\n";
$pubRaw = openssl_pkey_get_details(openssl_pkey_get_public($pubFile))["slh_dsa_sha2_128s"]["pub_key"];
$pubKey = openssl_pkey_new(["slh_dsa_sha2_128s" => ["pub_key" => $pubRaw]]);
var_dump(openssl_verify($data, $signature, $pubKey, 0));

echo "Different key\n";
$otherKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128S]);
var_dump(openssl_verify($data, $signature, openssl_pkey_get_details($otherKey)["key"], 0));

echo "Different algorithm\n";
$otherAlgKey = openssl_pkey_new(["private_key_type" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F]);
var_dump(openssl_verify($data, $signature, openssl_pkey_get_details($otherAlgKey)["key"], 0));

echo "Signatures of created keys\n";
$algs = [
    "slh_dsa_sha2_128f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_128F,
    "slh_dsa_sha2_192f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_192F,
    "slh_dsa_sha2_256f" => OPENSSL_KEYTYPE_SLH_DSA_SHA2_256F,
    "slh_dsa_shake_128f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_128F,
    "slh_dsa_shake_192f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_192F,
    "slh_dsa_shake_256f" => OPENSSL_KEYTYPE_SLH_DSA_SHAKE_256F,
];
foreach ($algs as $name => $type) {
    $key = openssl_pkey_new(["private_key_type" => $type]);
    $d = openssl_pkey_get_details($key);
    $raw = $d[$name];
    $otherPubKey = openssl_pkey_get_details(openssl_pkey_new(["private_key_type" => $type]))["key"];
    $pubKeys = [
        "pem" => $d["key"],
        "raw" => openssl_pkey_new([$name => ["pub_key" => $raw["pub_key"]]]),
    ];
    $privKeys = [
        "generated" => $key,
        "details" => openssl_pkey_new($d),
        "priv_key" => openssl_pkey_new([$name => ["priv_key" => $raw["priv_key"]]]),
    ];
    $ok = true;
    foreach ($privKeys as $privKey) {
        $ok = $ok && openssl_sign($data, $sig, $privKey, 0);
        foreach ($pubKeys as $pubKey) {
            $ok = $ok && openssl_verify($data, $sig, $pubKey, 0) === 1;
            $ok = $ok && openssl_verify($data . "x", $sig, $pubKey, 0) === 0;
        }
        $ok = $ok && openssl_verify($data, $sig, $otherPubKey, 0) === 0;
    }
    echo $name, ": ", $ok ? "ok" : "failed", "\n";
}
?>
--EXPECT--
Signature created by openssl pkeyutl
int(1)
int(0)
int(0)
int(0)
int(0)
Explicit digest
int(-1)
Public key created from raw key data
int(1)
Different key
int(0)
Different algorithm
int(0)
Signatures of created keys
slh_dsa_sha2_128f: ok
slh_dsa_sha2_192f: ok
slh_dsa_sha2_256f: ok
slh_dsa_shake_128f: ok
slh_dsa_shake_192f: ok
slh_dsa_shake_256f: ok
