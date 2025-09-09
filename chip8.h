#include <cstdint>
#include <fstream>
#include <chrono>
#include <random>
#include <cstdint>
#include <iostream>
const unsigned int START_ADDRESS = 0x200;
const unsigned int FONTSET_SIZE = 80;
const unsigned int FONTSET_START_ADDRESS = 0x50;
const unsigned int VIDEO_WIDTH = 64;
const unsigned int VIDEO_HEIGHT = 32;
const unsigned int VIDEO_BUFFER_SIZE = 64 * 32;

class Chip8 {
public:

  Chip8() : rand_gen(std::chrono::system_clock::now().time_since_epoch().count()) {
    pc = START_ADDRESS;
    
    // load font to memory
    for (size_t i = 0; i < FONTSET_SIZE; ++i) {
      memory[FONTSET_START_ADDRESS + i] = fontset[i];
    }
    rand_byte = std::uniform_int_distribution<uint8_t>(0, 255U);

    // Set up function pointer table
    table[0x0] = &Chip8::Table0;
    table[0x1] = &Chip8::OP_1NNN;
    table[0x2] = &Chip8::OP_2NNN;
    table[0x3] = &Chip8::OP_3XKK;
    table[0x4] = &Chip8::OP_4XKK;
    table[0x5] = &Chip8::OP_5XY0;
    table[0x6] = &Chip8::OP_6XKK;
    table[0x7] = &Chip8::OP_7XKK;
    table[0x8] = &Chip8::Table8;
    table[0x9] = &Chip8::OP_9XY0;
    table[0xA] = &Chip8::OP_ANNN;
    table[0xB] = &Chip8::OP_BNNN;
    table[0xC] = &Chip8::OP_CXKK;
    table[0xD] = &Chip8::OP_DXYN;
    table[0xE] = &Chip8::TableE;
    table[0xF] = &Chip8::TableF;

    for (size_t i = 0; i <= 0xE; i++)
    {
      table0[i] = &Chip8::OP_NULL;
      table8[i] = &Chip8::OP_NULL;
      tableE[i] = &Chip8::OP_NULL;
    }

    table0[0x0] = &Chip8::OP_00E0;
    table0[0xE] = &Chip8::OP_00EE;

    table8[0x0] = &Chip8::OP_8XY0;
    table8[0x1] = &Chip8::OP_8XY1;
    table8[0x2] = &Chip8::OP_8XY2;
    table8[0x3] = &Chip8::OP_8XY3;
    table8[0x4] = &Chip8::OP_8XY4;
    table8[0x5] = &Chip8::OP_8XY5;
    table8[0x6] = &Chip8::OP_8XY6;
    table8[0x7] = &Chip8::OP_8XY7;
    table8[0xE] = &Chip8::OP_8XYE;

    tableE[0x1] = &Chip8::OP_EXA1;
    tableE[0xE] = &Chip8::OP_EX9E;

    for (size_t i = 0; i <= 0x65; i++)
    {
      tableF[i] = &Chip8::OP_NULL;
    }

    tableF[0x07] = &Chip8::OP_FX07;
    tableF[0x0A] = &Chip8::OP_FX0A;
    tableF[0x15] = &Chip8::OP_FX15;
    tableF[0x18] = &Chip8::OP_FX18;
    tableF[0x1E] = &Chip8::OP_FX1E;
    tableF[0x29] = &Chip8::OP_FX29;
    tableF[0x33] = &Chip8::OP_FX33;
    tableF[0x55] = &Chip8::OP_FX55;
    tableF[0x65] = &Chip8::OP_FX65;  

  }

  void load_rom(const char* filename) {
    std::ifstream file(filename, std::ios::binary | std::ios::ate);
    if (file.is_open()) {
      std::streampos size = file.tellg();
      char* buffer = new char[size];
      file.seekg(0, std::ios::beg);
      file.read(buffer, size);
      file.close(); 
      
      for (size_t i = 0; i < size; ++i) {
        memory[START_ADDRESS + i] = buffer[i];
      }
      delete[] buffer;
    }
  }

  // cls
  void OP_00E0() {
    std::memset(video, 0, sizeof(video));
  }

  // ret
  void OP_00EE() {
    --sp;
    pc = stack[sp];
  }

  // jp
  void OP_1NNN() {
    const uint16_t jp_address = opcode & 0x0FFFu;
    pc = jp_address;
  }

  // call
  void OP_2NNN() {
    stack[sp] = pc;
    ++sp;
    pc = opcode & 0x0FFFu;
  }

  // se Vx, kk  
  void OP_3XKK() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8u;
    const uint8_t byte = opcode & 0x00FFu;
    pc += 2 * (registers[vx] == byte);
  }

  // sne Vx, kk  
  void OP_4XKK() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8u;
    const uint8_t byte = opcode & 0x00FFu;
    pc += 2 * (registers[vx] != byte);
  }
  
  // se Vx, Vy
  void OP_5XY0() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8u;
    const uint8_t vy = (opcode & 0x00F0u) >> 4u;

    pc += 2 * (registers[vx] == registers[vy]);
  }

  // ld Vx, byte
  void OP_6XKK() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8u;
    registers[vx] = opcode & 0x00FFu;
  }

  // add vx, byte
  void OP_7XKK() {
    const uint8_t byte = opcode & 0x00FFu;
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    registers[vx] += byte;
  }

  // ld vx, vy
  void OP_8XY0() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    registers[vx] = registers[vy];
  }

  // or vx, vy
  void OP_8XY1() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    registers[vx] = registers[vx] | registers[vy];
  }
  
  // and vx, vy
  void OP_8XY2() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    registers[vx] = registers[vx] & registers[vy];
  }

  // xor vx, vy
  void OP_8XY3() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    registers[vx] = registers[vx] ^ registers[vy];
  }

  // add vx, vy
  void OP_8XY4() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    uint16_t res = registers[vx] + registers[vy];
    registers[0xF] = (res > 255u);
    registers[vx] = res & 0xFFu;
  }

  // sub vx, vy
  void OP_8XY5() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    uint16_t res = registers[vx] - registers[vy];
    registers[0xF] = registers[vx] > registers[vy];
    registers[vx] = res & 0xFFu;
  }

  // shr vx
  void OP_8XY6() {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;
    registers[0xF] = (registers[vx] & 0x1u);
    registers[vx] >>= 1;
  }
 
  // subn vx, vy
  void OP_8XY7() {
    const uint8_t vx = (opcode & 0x0F00u) >> 8;
    const uint8_t vy = (opcode & 0x00F0u) >> 4;
    uint16_t res = registers[vy] - registers[vx];
    registers[0xF] = registers[vy] > registers[vx];
    registers[vx] = res & 0xFFu;
  }

  // shl vx, vy
  void OP_8XYE()
  {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;
    registers[0xF] = (registers[vx] & 0x80u) >> 7u;
    registers[vx] <<= 1;
  }

  // sne vx, vy
  void OP_9XY0()
  {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;
    uint8_t vy = (opcode & 0x00F0u) >> 4u;
    pc += 2 * (registers[vx] != registers[vy]);
  }
  
  // ld I, nnn
  void OP_ANNN() {
    index = opcode & 0x0FFFu;
  }
  
  // jp NNN + v0
  void OP_BNNN() {
    pc = registers[0] + (opcode & 0x0FFFu);
  }

  // rnd vx, kkk
  void OP_CXKK() {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;
    uint8_t byte = opcode & 0x00FFu;

    registers[vx] = rand_byte(rand_gen) & byte;
  }

  // drw vx, vy, nibble
  void OP_DXYN() {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;
    uint8_t vy = (opcode & 0x00F0u) >> 4u;
    uint8_t height = opcode & 0x000Fu;

    // Wrap if going beyond screen boundaries
    uint8_t x_pos = registers[vx] % VIDEO_WIDTH;
    uint8_t y_pos = registers[vy] % VIDEO_HEIGHT;

    registers[0xF] = 0;
    
    for (unsigned int row = 0; row < height; ++row)
    {
      uint8_t sprite_byte = memory[index + row];

      for (unsigned int col = 0; col < 8; ++col)
      {
        uint8_t sprite_pixel = sprite_byte & (0x80u >> col);
        uint32_t* screen_pixel = &video[(y_pos + row) * VIDEO_WIDTH + (x_pos + col)];
        if (sprite_pixel)
        {
          if (*screen_pixel == 0xFFFFFFFF)
          {
            registers[0xF] = 1;
          }
          *screen_pixel ^= 0xFFFFFFFF;
        }
      }
    }
  }

  // skp vx
  void OP_EX9E() {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;

    uint8_t key = registers[vx];

    if (keypad[key])
    {
      pc += 2;
    }
  }

  // sknp vx
  void OP_EXA1()
  {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;

    uint8_t key = registers[vx];

    if (!keypad[key])
    {
      pc += 2;
    }
  }
  
  // ld vx, dt 
  void OP_FX07()
  {
    uint8_t vx = (opcode & 0x0F00u) >> 8u;

    registers[vx] = delay_timer;
  }

  // ld vx, j
  void OP_FX0A()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    if (keypad[0])
    {
      registers[Vx] = 0;
    }
    else if (keypad[1])
    {
      registers[Vx] = 1;
    }
    else if (keypad[2])
    {
      registers[Vx] = 2;
    }
    else if (keypad[3])
    {
      registers[Vx] = 3;
    }
    else if (keypad[4])
    {
      registers[Vx] = 4;
    }
    else if (keypad[5])
    {
      registers[Vx] = 5;
    }
    else if (keypad[6])
    {
      registers[Vx] = 6;
    }
    else if (keypad[7])
    {
      registers[Vx] = 7;
    }
    else if (keypad[8])
    {
      registers[Vx] = 8;
    }
    else if (keypad[9])
    {
      registers[Vx] = 9;
    }
    else if (keypad[10])
    {
      registers[Vx] = 10;
    }
    else if (keypad[11])
    {
      registers[Vx] = 11;
    }
    else if (keypad[12])
    {
      registers[Vx] = 12;
    }
    else if (keypad[13])
    {
      registers[Vx] = 13;
    }
    else if (keypad[14])
    {
      registers[Vx] = 14;
    }
    else if (keypad[15])
    {
      registers[Vx] = 15;
    }
    else
    {
      pc -= 2;
    }
  }
  
  void OP_FX15()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    delay_timer = registers[Vx];
  }

  void OP_FX18()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    sound_timer = registers[Vx];
  }

  void OP_FX1E()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    index += registers[Vx];
  }

  void OP_FX29()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    uint8_t digit = registers[Vx];

    index = FONTSET_START_ADDRESS + (5 * digit);
  }

  void OP_FX33()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;
    uint8_t value = registers[Vx];

    // Ones-place
    memory[index + 2] = value % 10;
    value /= 10;

    // Tens-place
    memory[index + 1] = value % 10;
    value /= 10;

    // Hundreds-place
    memory[index] = value % 10;
  }

  void OP_FX55()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    for (uint8_t i = 0; i <= Vx; ++i)
    {
      memory[index + i] = registers[i];
    }
  }

  void OP_FX65()
  {
    uint8_t Vx = (opcode & 0x0F00u) >> 8u;

    for (uint8_t i = 0; i <= Vx; ++i)
    {
      registers[i] = memory[index + i];
    }
  }
 
  void OP_NULL() {}

  void Table0()
	{
		((*this).*(table0[opcode & 0x000Fu]))();
	}

	void Table8()
	{
		((*this).*(table8[opcode & 0x000Fu]))();
	}

	void TableE()
	{
		((*this).*(tableE[opcode & 0x000Fu]))();
	}

	void TableF()
	{
		((*this).*(tableF[opcode & 0x00FFu]))();
	}
  
  void Cycle()
  {
    // Fetch
    opcode = (memory[pc] << 8u) | memory[pc + 1];
    std::cout << opcode << "\n";
    pc += 2;

    // Decode and Execute
    ((*this).*(table[(opcode & 0xF000u) >> 12u]))();

    if (delay_timer > 0)
    {
      --delay_timer;
    }

    if (sound_timer > 0)
    {
      --sound_timer;
    }
  }

  uint8_t registers[16]{};
  uint8_t memory[4096]{};
  uint16_t index{};
  uint16_t pc{};
  uint16_t stack[16]{};
  uint8_t sp{};
  uint8_t delay_timer{};
  uint8_t sound_timer{};
  uint8_t keypad[16]{};
  uint32_t video[VIDEO_BUFFER_SIZE]{};
  uint16_t opcode{};
  
  std::default_random_engine rand_gen;
  std::uniform_int_distribution<uint8_t> rand_byte;
  
  typedef void (Chip8::*Chip8Func)();
	Chip8Func table[0xF + 1];
	Chip8Func table0[0xE + 1];
	Chip8Func table8[0xE + 1];
	Chip8Func tableE[0xE + 1];
	Chip8Func tableF[0x65 + 1];


  uint8_t fontset[FONTSET_SIZE] =
  {
    0xF0, 0x90, 0x90, 0x90, 0xF0, // 0
    0x20, 0x60, 0x20, 0x20, 0x70, // 1
    0xF0, 0x10, 0xF0, 0x80, 0xF0, // 2
    0xF0, 0x10, 0xF0, 0x10, 0xF0, // 3
    0x90, 0x90, 0xF0, 0x10, 0x10, // 4
    0xF0, 0x80, 0xF0, 0x10, 0xF0, // 5
    0xF0, 0x80, 0xF0, 0x90, 0xF0, // 6
    0xF0, 0x10, 0x20, 0x40, 0x40, // 7
    0xF0, 0x90, 0xF0, 0x90, 0xF0, // 8
    0xF0, 0x90, 0xF0, 0x10, 0xF0, // 9
    0xF0, 0x90, 0xF0, 0x90, 0x90, // A
    0xE0, 0x90, 0xE0, 0x90, 0xE0, // B
    0xF0, 0x80, 0x80, 0x80, 0xF0, // C
    0xE0, 0x90, 0x90, 0x90, 0xE0, // D
    0xF0, 0x80, 0xF0, 0x80, 0xF0, // E
    0xF0, 0x80, 0xF0, 0x80, 0x80  // F
  };
  
};

