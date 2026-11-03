#include "as5600.h"
#include "uart_report.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

/* This model reacts to SCL edges and START/STOP, not to driver read calls.
 * Every lane has its own value, ACK availability and magnetic status. */
enum phase { IDLE, RX_BYTE, SLAVE_ACK, TX_BYTE, MASTER_ACK };
static struct {
    uint8_t master_sda, slave_sda, all, present, stuck_sda;
    uint8_t ack_address, ack_register, ack_read;
    bool scl, stuck_scl, reading, ack_clocked;
    enum phase phase;
    unsigned bits, rx_index, tx_index, starts, stops, master_acks, master_nacks;
    unsigned log_count, elapsed;
    uint8_t rx_byte, reg, ack_mask, status[6], log[32];
    uint16_t raw[6];
} sim;

static void slave_tx_bit(void)
{
    sim.slave_sda = sim.all;
    for (unsigned i = 0; i < 6; ++i) {
        if (!(sim.present & (1U << i))) continue;
        uint8_t value;
        if (sim.reg == 0x0B) value = sim.status[i];
        else {
            assert(sim.reg == 0x0C);
            /* Reserved high bits exercise the driver's 12-bit mask. */
            value = sim.tx_index == 0 ? (uint8_t)(0xF0U | (sim.raw[i] >> 8))
                                      : (uint8_t)sim.raw[i];
        }
        if (!(value & (0x80U >> sim.bits))) sim.slave_sda &= (uint8_t)~(1U << i);
    }
}

static void sim_sda(uint8_t release)
{
    release &= sim.all;
    if (sim.scl && release != sim.master_sda) {
        if (release == 0) {
            ++sim.starts;
            sim.phase = RX_BYTE;
            sim.rx_index = sim.bits = 0;
            sim.rx_byte = 0;
            sim.reading = false;
            sim.slave_sda = sim.all;
        } else {
            assert(release == sim.all);
            ++sim.stops;
            sim.phase = IDLE;
            sim.slave_sda = sim.all;
        }
    }
    sim.master_sda = release;
}

static uint8_t sim_read_sda(void)
{
    return sim.master_sda & sim.slave_sda & (uint8_t)~sim.stuck_sda;
}

static void received_byte(void)
{
    assert(sim.log_count < sizeof(sim.log));
    sim.log[sim.log_count++] = sim.rx_byte;
    if (sim.rx_index++ == 0) {
        assert(sim.rx_byte == 0x6C || sim.rx_byte == 0x6D);
        sim.reading = (sim.rx_byte & 1U) != 0;
        sim.ack_mask = sim.present & (sim.reading ? sim.ack_read : sim.ack_address);
    } else {
        assert(!sim.reading);
        sim.reg = sim.rx_byte;
        sim.ack_mask = sim.present & sim.ack_register;
    }
}

static void sim_scl(bool release)
{
    bool next = release && !sim.stuck_scl;
    if (next == sim.scl) return;
    sim.scl = next;
    if (next) {
        switch (sim.phase) {
        case RX_BYTE:
            assert(sim.master_sda == 0 || sim.master_sda == sim.all);
            sim.rx_byte = (uint8_t)((sim.rx_byte << 1) | (sim.master_sda != 0));
            if (++sim.bits == 8) received_byte();
            break;
        case SLAVE_ACK: sim.ack_clocked = true; break;
        case TX_BYTE:
            assert(sim.master_sda == sim.all); /* Never drive high against sensor. */
            ++sim.bits;
            break;
        case MASTER_ACK:
            if (sim.master_sda == 0) ++sim.master_acks;
            else { assert(sim.master_sda == sim.all); ++sim.master_nacks; }
            break;
        default: break;
        }
    } else {
        switch (sim.phase) {
        case RX_BYTE:
            if (sim.bits == 8) {
                sim.phase = SLAVE_ACK;
                sim.ack_clocked = false;
                sim.slave_sda = sim.all & (uint8_t)~sim.ack_mask;
            }
            break;
        case SLAVE_ACK:
            if (sim.ack_clocked) {
                sim.slave_sda = sim.all;
                sim.bits = 0;
                sim.rx_byte = 0;
                if (sim.reading) {
                    sim.phase = TX_BYTE;
                    sim.tx_index = 0;
                    slave_tx_bit();
                } else sim.phase = RX_BYTE;
            }
            break;
        case TX_BYTE:
            if (sim.bits == 8) { sim.phase = MASTER_ACK; sim.slave_sda = sim.all; }
            else slave_tx_bit();
            break;
        case MASTER_ACK:
            if (sim.master_sda == 0) {
                ++sim.tx_index;
                sim.bits = 0;
                sim.phase = TX_BYTE;
                slave_tx_bit();
            } else sim.phase = IDLE;
            break;
        default: break;
        }
    }
}

static bool sim_read_scl(void) { return sim.scl; }
static void sim_delay(uint32_t us)
{
    sim.elapsed += us;
    assert(sim.elapsed < 1000000U); /* A wedged bus must have a finite timeout. */
}

static parallel_i2c_t reset_bus(uint8_t count)
{
    memset(&sim, 0, sizeof(sim));
    sim.all = (uint8_t)((1U << count) - 1U);
    sim.present = sim.master_sda = sim.slave_sda = sim.all;
    sim.ack_address = sim.ack_register = sim.ack_read = sim.all;
    const uint16_t raw[] = {0, 1024, 2048, 3072, 4095, 1234};
    for (unsigned i = 0; i < 6; ++i) { sim.status[i] = 0x20; sim.raw[i] = raw[i]; }
    const parallel_i2c_io_t io = {sim_sda, sim_read_sda, sim_scl, sim_read_scl, sim_delay};
    parallel_i2c_t bus;
    assert(parallel_i2c_init(&bus, &io, count, 10, 1000));
    return bus;
}

static void test_angles_and_sequence(uint8_t count)
{
    parallel_i2c_t bus = reset_bus(count);
    as5600_sample_t samples[6];
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < count; ++i) {
        assert(samples[i].result == AS5600_OK);
        assert(samples[i].raw == sim.raw[i]);
        assert(samples[i].status == 0x20);
    }
    const uint8_t expected[] = {0x6C, 0x0B, 0x6D, 0x6C, 0x0C, 0x6D};
    assert(sim.log_count == sizeof(expected));
    assert(memcmp(sim.log, expected, sizeof(expected)) == 0);
    assert(sim.starts == 4 && sim.stops == 2);
    assert(sim.master_acks == 1 && sim.master_nacks == 2);
    assert(sim.scl && sim_read_sda() == sim.all);
}

static void test_faults(void)
{
    as5600_sample_t samples[6];
    parallel_i2c_t bus = reset_bus(6);
    as5600_read_all(&bus, samples);
    /* Previously good channels must not retain a stale value after removal. */
    sim.present &= (uint8_t)~0x12U;
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < 6; ++i) {
        assert(samples[i].result == ((0x12U & (1U << i)) ? AS5600_I2C_ERROR : AS5600_OK));
        assert(samples[i].raw == ((0x12U & (1U << i)) ? 0 : sim.raw[i]));
    }
    for (unsigned step = 0; step < 3; ++step) {
        bus = reset_bus(6);
        uint8_t *ack = step == 0 ? &sim.ack_address : step == 1 ? &sim.ack_register : &sim.ack_read;
        *ack &= (uint8_t)~4U;
        as5600_read_all(&bus, samples);
        for (unsigned i = 0; i < 6; ++i)
            assert(samples[i].result == (i == 2 ? AS5600_I2C_ERROR : AS5600_OK));
    }
    bus = reset_bus(6);
    sim.present = 0;
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < 6; ++i) assert(samples[i].result == AS5600_I2C_ERROR);

    bus = reset_bus(6);
    sim.stuck_sda = 0x04;
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < 6; ++i)
        assert(samples[i].result == (i == 2 ? AS5600_I2C_ERROR : AS5600_OK));
    assert(sim.stops == 4); /* Recovery STOP and read STOP, for each register. */

    bus = reset_bus(6);
    sim.stuck_scl = true;
    sim.scl = false;
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < 6; ++i) assert(samples[i].result == AS5600_I2C_ERROR);
    assert(sim.elapsed < 10000U);
    sim.stuck_scl = false;
    as5600_read_all(&bus, samples);
    for (unsigned i = 0; i < 6; ++i) assert(samples[i].result == AS5600_OK);
}

static void test_magnets_and_reporting(void)
{
    parallel_i2c_t bus = reset_bus(6);
    sim.status[1] = 0;
    sim.status[2] = 0x30;
    sim.status[3] = 0x28;
    sim.present &= (uint8_t)~0x20U;
    as5600_sample_t samples[6];
    as5600_read_all(&bus, samples);
    assert(samples[0].result == AS5600_OK);
    assert(samples[1].result == AS5600_NO_MAGNET);
    assert(samples[2].result == AS5600_MAGNET_WEAK);
    assert(samples[3].result == AS5600_MAGNET_STRONG);
    assert(samples[5].result == AS5600_I2C_ERROR);
    assert(as5600_millidegrees(0) == 0);
    assert(as5600_millidegrees(1024) == 90000);
    assert(as5600_millidegrees(2048) == 180000);
    assert(as5600_millidegrees(4095) == 359912);
    char line[512];
    size_t n = uart_report_format(line, sizeof(line), 4294967295UL, samples, 6);
    assert(n && n == strlen(line) && strcmp(line + n - 2, "\r\n") == 0);
    assert(strstr(line, "t=4294967295 ms"));
    assert(strstr(line, "E1=0.000 deg raw=0 [OK]"));
    assert(strstr(line, "E2=-- [NO_MAG]"));
    assert(strstr(line, "E3=-- [MAG_WEAK]"));
    assert(strstr(line, "E4=-- [MAG_STRONG]"));
    assert(strstr(line, "E5=359.912 deg raw=4095 [OK]"));
    assert(strstr(line, "E6=-- [I2C_ERR]"));
    char small[8];
    memset(small, '!', sizeof(small));
    assert(uart_report_format(small, 7, 100, samples, 6) == 0);
    assert(small[7] == '!');
    assert(uart_report_format(line, 0, 0, samples, 6) == 0);
    assert(uart_report_format(line, sizeof(line), 0, samples, 7) == 0);
    assert(uart_report_format(line, sizeof(line), 0, samples, 4) > 0);
    assert(strstr(line, "E5=") == NULL);
}

int main(void)
{
    test_angles_and_sequence(1);
    test_angles_and_sequence(4);
    test_angles_and_sequence(6);
    test_faults();
    test_magnets_and_reporting();
    puts("PASS: 1/4/6 lanes, distinct angles, register/START/STOP/ACK sequence,");
    puts("      missing sensors, each NACK stage, stuck SDA/SCL, reconnect,");
    puts("      magnet flags, angle boundaries, UART formatting and buffer bounds.");
    return 0;
}
