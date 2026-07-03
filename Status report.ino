#include <SPI.h>
#include <MFRC522.h>

#define RST_PIN    D1 
#define SS_PIN     D2 

MFRC522 mfrc522(SS_PIN, RST_PIN);
MFRC522::MIFARE_Key key;

void setup() {
  Serial.begin(115200);
  SPI.begin();
  mfrc522.PCD_Init();
  
  // Set default factory security key (all 0xFF) to unlock the sectors
  for (byte i = 0; i < 6; i++) key.keyA[i] = 0xFF;
  
  Serial.println("\n=============================================");
  Serial.println("🏆 ADVANCED CARD DIAGNOSTIC SYSTEM INITIALIZED");
  Serial.println("=============================================");
  Serial.println("Place your card squarely on the reader to evaluate...");
}

void loop() {
  if ( ! mfrc522.PICC_IsNewCardPresent()) return;
  if ( ! mfrc522.PICC_ReadCardSerial()) return;

  Serial.println("\n🔍 Starting Full-Card Memory Evaluation...");
  Serial.println("---------------------------------------------");

  int totalSafeBlocks = 47; // 47 user data blocks available on Classic 1K
  int emptyBlocksCount = 0;
  int activeDataBlocksCount = 0;
  int lockedSectorsCount = 0;

  // Loop through all 64 blocks on the card sequentially
  for (byte blockNum = 0; blockNum < 64; blockNum++) {
    
    // 1. EVALUATE SYSTEM BLOCKS (Protected Architecture)
    if ((blockNum & 3) == 3) {
      // Sector Trailer Block containing cryptographic Keys
      continue; 
    }
    if (blockNum == 0) {
      // Block 0 is hardcoded factory data. Read it but don't count it as user memory.
      Serial.print("🏭 [Factory Block 0] Unique Device ID Detected: ");
      for (byte i = 0; i < mfrc522.uid.size; i++) {
        Serial.print(mfrc522.uid.uidByte[i] < 0x10 ? " 0" : " ");
        Serial.print(mfrc522.uid.uidByte[i], HEX);
      }
      Serial.println();
      continue;
    }

    // 2. CRYPTOGRAPHIC HANDSHAKE
    MFRC522::StatusCode status;
    status = mfrc522.PCD_Authenticate(MFRC522::PICC_CMD_MF_AUTH_KEY_A, blockNum, &key, &(mfrc522.uid));
    if (status != MFRC522::STATUS_OK) {
      // Security mismatch: Factory keys do not work on this entire sector zone
      byte currentSector = blockNum / 4;
      Serial.print("🔒 [Access Denied] Sector ");
      Serial.print(currentSector);
      Serial.println(" is encrypted with a custom key.");
      
      lockedSectorsCount++;
      // Fast forward past the rest of this locked sector (3 remaining blocks)
      blockNum += (3 - (blockNum & 3)); 
      continue;
    }

    // 3. READ THE RAW RAW BLOCK DATA
    byte buffer[18];
    byte size = sizeof(buffer);
    status = mfrc522.MIFARE_Read(blockNum, buffer, &size);
    
    if (status == MFRC522::STATUS_OK) {
      bool blockIsEmpty = true;
      
      // Look through all 16 bytes for any non-zero or active data markers
      for (byte i = 0; i < 16; i++) {
        if (buffer[i] != 0x00) {
          blockIsEmpty = false;
          break;
        }
      }

      if (blockIsEmpty) {
        emptyBlocksCount++;
      } else {
        activeDataBlocksCount++;
        
        // Print the active text string layout cleanly
        Serial.print("📍 [Data Block ");
        Serial.print(blockNum < 10 ? "0" : "");
        Serial.print(blockNum);
        Serial.print("]: \"");
        for (byte i = 0; i < 16; i++) {
          if (buffer[i] >= 32 && buffer[i] <= 126) {
            Serial.write(buffer[i]); // Show character
          } else {
            Serial.print("."); // Filter unprintable code points safely
          }
        }
        Serial.println("\"");
      }
    }
  }

  // Calculate the final modified capacity values based on locked blocks
  int accessibleBlocks = totalSafeBlocks - (lockedSectorsCount * 3);

  // =============================================
  // 📋 CARD STATUS REPORT GENERATION
  // =============================================
  Serial.println("\n=============================================");
  Serial.println("📋 EXECUTIVE CARD DIAGNOSTIC SUMMARY");
  Serial.println("=============================================");
  
  if (lockedSectorsCount == 16) {
    Serial.println("❌ STATUS: ENCRYPTED / BLOCKED");
    Serial.println("👉 This card cannot be reused. It is locked by an external proprietary system.");
  } 
  else if (activeDataBlocksCount == 0 && lockedSectorsCount == 0) {
    Serial.println("✨ STATUS: BRAND NEW / BLANK");
    Serial.println("👉 The entire user storage space is completely clean and empty (all 0x00).");
    Serial.println("👉 Perfect condition for immediate writing.");
  } 
  else {
    Serial.println("💾 STATUS: ACTIVE DATA ON CARD");
    Serial.print("👉 Active Data Blocks Found: "); Serial.print(activeDataBlocksCount); Serial.println(" / 47");
    Serial.print("👉 Empty Space Blocks Left:  "); Serial.print(emptyBlocksCount); Serial.println(" / 47");
    
    // Calculate memory saturation percentage
    float utilization = ((float)activeDataBlocksCount / (float)accessibleBlocks) * 100.0;
    Serial.print("👉 Storage Utilization Rate: "); Serial.print(utilization, 1); Serial.println("%");
    
    if (lockedSectorsCount > 0) {
      Serial.print("⚠️ WARNING: "); Serial.print(lockedSectorsCount); 
      Serial.println(" sector(s) cannot be checked because their system keys were changed.");
    }
  }
  Serial.println("=============================================\n");

  // Soft disconnect and cooldown phase
  mfrc522.PICC_HaltA();
  mfrc522.PCD_StopCrypto1();
  delay(6000); 
}

