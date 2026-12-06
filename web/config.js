// config.js
// Broker address. To test locally open the page with ?broker=ws://127.0.0.1:9001
window.GAD_CONFIG = {
  // To replace with the EMQX Serverless deployment address (port 8084, path /mqtt)
  brokerUrl: "wss://xc6f0931.ala.eu-central-1.emqxsl.com:8084/mqtt",
  topicRoot: "gad/v1",
  adminUser: "admin",
};
