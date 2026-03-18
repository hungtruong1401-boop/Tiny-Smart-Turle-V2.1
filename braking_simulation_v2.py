import matplotlib.pyplot as plt
import numpy as np
import random

NUM_SIMULATIONS = 10


def simulate_braking(target_distance, initial_velocity, sampling_interval, reduction_factor, tolerance_percent,
                     noise_enabled=False, noise_position_ratio=2/3, noise_measurement_percent=100,
                     verbose=False):
    """
    Mô phỏng hệ thống giảm tốc động (có hỗ trợ nhiễu)

    Parameters:
    - target_distance: quãng đường cần đi (m)
    - initial_velocity: vận tốc ban đầu (m/s)
    - sampling_interval: khoảng thời gian lấy mẫu (s)
    - reduction_factor: hệ số giảm tốc K (0 < K < 1)
    - tolerance_percent: sai số (%)
    - noise_enabled: nhiễu có xảy ra trong lần chạy này không
    - noise_position_ratio: tỉ lệ vị trí bắt đầu xảy ra nhiễu (0-1)
    - noise_measurement_percent: giá trị đo = bao nhiêu % giá trị thực khi có nhiễu
    """
    tolerance_distance = (tolerance_percent / 100) * target_distance
    noise_trigger_position = noise_position_ratio * target_distance

    actual_position = 0.0
    current_velocity = initial_velocity
    current_time = 0.0
    velocity_reduction_count = 0

    actual_pos_hist = [actual_position]
    measured_pos_hist = [actual_position]
    t_hist = [current_time]
    vel_hist = [current_velocity]
    reduction_events = []

    MAX_ITER = 1000000
    iteration = 0

    while iteration < MAX_ITER:
        iteration += 1

        # Tính vị trí đo được (có thể bị ảnh hưởng bởi nhiễu)
        if noise_enabled and actual_position >= noise_trigger_position:
            measured_position = actual_position * (noise_measurement_percent / 100)
        else:
            measured_position = actual_position

        # Kiểm tra điều kiện dừng (controller chỉ biết giá trị đo được)
        remaining_measured = target_distance - measured_position
        if remaining_measured <= tolerance_distance:
            break

        # An toàn: dừng nếu vị trí thực vượt quá xa mục tiêu
        if actual_position >= target_distance * 2:
            if verbose:
                print(f"   ⚠️  Dừng an toàn: vị trí thực ({actual_position:.2f}m) vượt 2x mục tiêu")
            break

        distance_step = current_velocity * sampling_interval

        # Quyết định dựa trên vị trí đo được
        if (measured_position + distance_step) > target_distance:
            old_velocity = current_velocity
            current_velocity *= reduction_factor
            velocity_reduction_count += 1

            reduction_events.append({
                'time': current_time,
                'actual_position': actual_position,
                'measured_position': measured_position,
                'old_velocity': old_velocity,
                'new_velocity': current_velocity,
                'reduction_number': velocity_reduction_count
            })

            if verbose:
                noise_tag = " [NHIỄU]" if (noise_enabled and actual_position >= noise_trigger_position) else ""
                print(f"   ⚡ Giảm tốc #{velocity_reduction_count}: t={current_time:.2f}s | "
                      f"Thực={actual_position:.4f}m | Đo={measured_position:.4f}m | "
                      f"v: {old_velocity:.4f} → {current_velocity:.4f} m/s{noise_tag}")
        else:
            actual_position += distance_step
            current_time += sampling_interval

            # Cập nhật measured position sau khi di chuyển
            if noise_enabled and actual_position >= noise_trigger_position:
                measured_position = actual_position * (noise_measurement_percent / 100)
            else:
                measured_position = actual_position

            actual_pos_hist.append(actual_position)
            measured_pos_hist.append(measured_position)
            t_hist.append(current_time)
            vel_hist.append(current_velocity)

    return {
        'actual_pos_hist': np.array(actual_pos_hist),
        'measured_pos_hist': np.array(measured_pos_hist),
        't_hist': np.array(t_hist),
        'vel_hist': np.array(vel_hist),
        'reduction_count': velocity_reduction_count,
        'final_actual_position': actual_position,
        'final_measured_position': measured_position,
        'final_time': current_time,
        'final_velocity': current_velocity,
        'reduction_events': reduction_events,
        'tolerance_distance': tolerance_distance,
        'noise_enabled': noise_enabled
    }


def run_simulations(target_distance, initial_velocity, sampling_interval, reduction_factor, tolerance_percent,
                    noise_probability, noise_position_ratio, noise_measurement_percent):
    """
    Chạy 1 lần lý tưởng + 10 lần mô phỏng (có xác suất nhiễu)
    """
    print("\n" + "=" * 70)
    print("CHẠY MÔ PHỎNG")
    print("=" * 70)

    # --- 1. Chạy lý tưởng (không nhiễu) ---
    print("\n▶️  Mô phỏng lý tưởng (không nhiễu)...")
    ideal_result = simulate_braking(
        target_distance, initial_velocity, sampling_interval, reduction_factor, tolerance_percent,
        noise_enabled=False, verbose=True
    )
    print(f"   ✅ Dừng tại: {ideal_result['final_actual_position']:.4f}m | "
          f"t={ideal_result['final_time']:.2f}s | "
          f"Giảm tốc: {ideal_result['reduction_count']} lần")

    # --- 2. Chạy 10 lần có xác suất nhiễu ---
    all_results = []
    noisy_example = None

    print(f"\n▶️  Chạy {NUM_SIMULATIONS} lần mô phỏng (xác suất nhiễu: {noise_probability * 100:.0f}%)...")
    print("-" * 70)

    for i in range(NUM_SIMULATIONS):
        has_noise = random.random() < noise_probability

        result = simulate_braking(
            target_distance, initial_velocity, sampling_interval, reduction_factor, tolerance_percent,
            noise_enabled=has_noise,
            noise_position_ratio=noise_position_ratio,
            noise_measurement_percent=noise_measurement_percent,
            verbose=False
        )
        result['run_index'] = i + 1
        all_results.append(result)

        status = "🔴 CÓ NHIỄU" if has_noise else "🟢 Không nhiễu"
        print(f"   Lần {i + 1:>2}: {status} | Vị trí dừng: {result['final_actual_position']:.4f}m | "
              f"t={result['final_time']:.2f}s | Giảm tốc: {result['reduction_count']} lần")

        if has_noise and noisy_example is None:
            noisy_example = result

    # Nếu không có lần nào xảy ra nhiễu → chạy bắt buộc 1 lần có nhiễu để vẽ đồ thị
    if noisy_example is None:
        print(f"\n   ⚠️  Không có lần nào xảy ra nhiễu. Chạy bổ sung 1 lần bắt buộc có nhiễu...")
        noisy_example = simulate_braking(
            target_distance, initial_velocity, sampling_interval, reduction_factor, tolerance_percent,
            noise_enabled=True,
            noise_position_ratio=noise_position_ratio,
            noise_measurement_percent=noise_measurement_percent,
            verbose=True
        )
        print(f"   ✅ Lần bổ sung | Dừng tại: {noisy_example['final_actual_position']:.4f}m")

    print("-" * 70)
    return ideal_result, noisy_example, all_results


def compute_average(all_results, sampling_interval):
    """
    Tính trung bình vị trí và vận tốc của tất cả các lần mô phỏng
    bằng cách nội suy trên trục thời gian chung
    """
    max_time = max(r['final_time'] for r in all_results)
    common_t = np.arange(0, max_time + sampling_interval, sampling_interval)

    interpolated_positions = []
    interpolated_velocities = []

    for result in all_results:
        interp_pos = np.interp(common_t, result['t_hist'], result['actual_pos_hist'],
                               right=result['actual_pos_hist'][-1])
        interp_vel = np.interp(common_t, result['t_hist'], result['vel_hist'],
                               right=result['vel_hist'][-1])
        interpolated_positions.append(interp_pos)
        interpolated_velocities.append(interp_vel)

    avg_pos = np.mean(interpolated_positions, axis=0)
    avg_vel = np.mean(interpolated_velocities, axis=0)
    std_pos = np.std(interpolated_positions, axis=0)

    return common_t, avg_pos, avg_vel, std_pos, interpolated_positions


def plot_results(ideal_result, noisy_result, all_results, target_distance, sampling_interval,
                 reduction_factor, noise_params):
    """
    Vẽ 3 cặp đồ thị: Lý tưởng | Có nhiễu | Trung bình 10 lần
    Mỗi cặp gồm đồ thị vị trí (trên) và vận tốc (dưới)
    """
    common_t, avg_pos, avg_vel, std_pos, all_interp_pos = compute_average(all_results, sampling_interval)

    fig, axes = plt.subplots(2, 3, figsize=(20, 10))
    fig.suptitle('MÔ PHỎNG HỆ THỐNG PHANH ĐỘNG - SO SÁNH CÓ / KHÔNG NHIỄU',
                 fontsize=15, fontweight='bold')

    ideal_color = '#2196F3'
    noisy_color = '#F44336'
    avg_color = '#4CAF50'

    # ======================== CỘT 1: LÝ TƯỞNG ========================
    ax_pos_1 = axes[0, 0]
    ax_vel_1 = axes[1, 0]

    ax_pos_1.set_title('Không có nhiễu (Lý tưởng)', fontsize=12, fontweight='bold', color=ideal_color)
    ax_pos_1.plot(ideal_result['t_hist'], ideal_result['actual_pos_hist'], '-o',
                  linewidth=2, markersize=3, color=ideal_color, label='Vị trí')
    ax_pos_1.axhline(y=target_distance, color='red', linestyle='--', linewidth=1.5,
                     alpha=0.6, label=f'Đích: {target_distance}m')
    ax_pos_1.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_pos_1.set_ylabel('Vị trí (m)', fontweight='bold')
    ax_pos_1.legend(fontsize=9)
    ax_pos_1.grid(True, alpha=0.3)
    info1 = (f"Dừng tại: {ideal_result['final_actual_position']:.4f} m\n"
             f"Thời gian: {ideal_result['final_time']:.2f} s\n"
             f"Giảm tốc: {ideal_result['reduction_count']} lần\n"
             f"v cuối: {ideal_result['final_velocity']:.4f} m/s")
    ax_pos_1.text(0.03, 0.97, info1, transform=ax_pos_1.transAxes, fontsize=9,
                  verticalalignment='top',
                  bbox=dict(boxstyle='round', facecolor='lightyellow', alpha=0.9, edgecolor='gray'))

    ax_vel_1.plot(ideal_result['t_hist'], ideal_result['vel_hist'], '-o',
                  linewidth=2, markersize=3, color=ideal_color, label='Vận tốc')
    ax_vel_1.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_vel_1.set_ylabel('Vận tốc (m/s)', fontweight='bold')
    ax_vel_1.legend(fontsize=9)
    ax_vel_1.grid(True, alpha=0.3)

    # ======================== CỘT 2: CÓ NHIỄU ========================
    ax_pos_2 = axes[0, 1]
    ax_vel_2 = axes[1, 1]

    ax_pos_2.set_title('Có nhiễu', fontsize=12, fontweight='bold', color=noisy_color)

    # Vị trí thực
    ax_pos_2.plot(noisy_result['t_hist'], noisy_result['actual_pos_hist'], '-o',
                  linewidth=2, markersize=3, color=noisy_color, label='Vị trí thực')
    # Vị trí đo được (bị nhiễu)
    ax_pos_2.plot(noisy_result['t_hist'], noisy_result['measured_pos_hist'], '--',
                  linewidth=1.5, color='orange', label='Vị trí đo được')
    # Tham chiếu lý tưởng
    ax_pos_2.plot(ideal_result['t_hist'], ideal_result['actual_pos_hist'], '-',
                  linewidth=1, color=ideal_color, alpha=0.3, label='Lý tưởng (tham chiếu)')

    ax_pos_2.axhline(y=target_distance, color='red', linestyle='--', linewidth=1.5,
                     alpha=0.6, label=f'Đích: {target_distance}m')

    # Đánh dấu vị trí bắt đầu nhiễu
    noise_trigger = noise_params['position_ratio'] * target_distance
    ax_pos_2.axhline(y=noise_trigger, color='purple', linestyle=':', linewidth=1.5,
                     alpha=0.7, label=f'Vị trí nhiễu: {noise_trigger:.1f}m')

    ax_pos_2.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_pos_2.set_ylabel('Vị trí (m)', fontweight='bold')
    ax_pos_2.legend(fontsize=8, loc='upper left')
    ax_pos_2.grid(True, alpha=0.3)

    deviation = abs(noisy_result['final_actual_position'] - ideal_result['final_actual_position'])
    info2 = (f"Dừng tại (thực): {noisy_result['final_actual_position']:.4f} m\n"
             f"Thời gian: {noisy_result['final_time']:.2f} s\n"
             f"Giảm tốc: {noisy_result['reduction_count']} lần\n"
             f"Sai lệch vs lý tưởng: {deviation:.4f} m")
    ax_pos_2.text(0.03, 0.97, info2, transform=ax_pos_2.transAxes, fontsize=9,
                  verticalalignment='top',
                  bbox=dict(boxstyle='round', facecolor='mistyrose', alpha=0.9, edgecolor='gray'))

    ax_vel_2.plot(noisy_result['t_hist'], noisy_result['vel_hist'], '-o',
                  linewidth=2, markersize=3, color=noisy_color, label='Vận tốc (có nhiễu)')
    ax_vel_2.plot(ideal_result['t_hist'], ideal_result['vel_hist'], '-',
                  linewidth=1, color=ideal_color, alpha=0.3, label='Lý tưởng')
    ax_vel_2.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_vel_2.set_ylabel('Vận tốc (m/s)', fontweight='bold')
    ax_vel_2.legend(fontsize=9)
    ax_vel_2.grid(True, alpha=0.3)

    # ======================== CỘT 3: TRUNG BÌNH 10 LẦN ========================
    ax_pos_3 = axes[0, 2]
    ax_vel_3 = axes[1, 2]

    ax_pos_3.set_title(f'Trung bình {NUM_SIMULATIONS} lần mô phỏng',
                       fontsize=12, fontweight='bold', color=avg_color)

    # Vẽ từng lần chạy (mờ) để thấy phân bố
    for i, interp_pos in enumerate(all_interp_pos):
        label = 'Các lần chạy' if i == 0 else None
        ax_pos_3.plot(common_t, interp_pos, '-', linewidth=0.7, alpha=0.25, color='gray', label=label)

    # Trung bình + dải sai số chuẩn
    ax_pos_3.plot(common_t, avg_pos, '-', linewidth=2.5, color=avg_color, label='Trung bình')
    ax_pos_3.fill_between(common_t, avg_pos - std_pos, avg_pos + std_pos,
                          alpha=0.2, color=avg_color, label='±1σ')

    # Tham chiếu lý tưởng
    ideal_interp = np.interp(common_t, ideal_result['t_hist'], ideal_result['actual_pos_hist'],
                             right=ideal_result['actual_pos_hist'][-1])
    ax_pos_3.plot(common_t, ideal_interp, '--', linewidth=1.5, color=ideal_color,
                  alpha=0.5, label='Lý tưởng')

    ax_pos_3.axhline(y=target_distance, color='red', linestyle='--', linewidth=1.5, alpha=0.6)
    ax_pos_3.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_pos_3.set_ylabel('Vị trí (m)', fontweight='bold')
    ax_pos_3.legend(fontsize=8, loc='lower right')
    ax_pos_3.grid(True, alpha=0.3)

    noisy_count = sum(1 for r in all_results if r['noise_enabled'])
    final_positions = [r['final_actual_position'] for r in all_results]
    info3 = (f"Có nhiễu: {noisy_count}/{NUM_SIMULATIONS} lần\n"
             f"TB vị trí dừng: {np.mean(final_positions):.4f} m\n"
             f"Độ lệch chuẩn: {np.std(final_positions):.4f} m\n"
             f"Min: {np.min(final_positions):.4f} m\n"
             f"Max: {np.max(final_positions):.4f} m")
    ax_pos_3.text(0.03, 0.97, info3, transform=ax_pos_3.transAxes, fontsize=9,
                  verticalalignment='top',
                  bbox=dict(boxstyle='round', facecolor='honeydew', alpha=0.9, edgecolor='gray'))

    # Vận tốc trung bình
    ax_vel_3.plot(common_t, avg_vel, '-', linewidth=2.5, color=avg_color, label='TB Vận tốc')
    ax_vel_3.plot(ideal_result['t_hist'], ideal_result['vel_hist'], '--',
                  linewidth=1.5, color=ideal_color, alpha=0.5, label='Lý tưởng')
    ax_vel_3.set_xlabel('Thời gian (s)', fontweight='bold')
    ax_vel_3.set_ylabel('Vận tốc (m/s)', fontweight='bold')
    ax_vel_3.legend(fontsize=9)
    ax_vel_3.grid(True, alpha=0.3)

    plt.tight_layout()
    plt.savefig('braking_simulation_result.png', dpi=150, bbox_inches='tight')
    print("   💾 Đã lưu đồ thị: braking_simulation_result.png")
    plt.show()


def print_summary(ideal_result, noisy_result, all_results, target_distance):
    """
    In bảng tóm tắt kết quả mô phỏng
    """
    print("\n" + "=" * 80)
    print("TỔNG KẾT KẾT QUẢ MÔ PHỎNG")
    print("=" * 80)

    header = f"{'Trường hợp':<35} {'Vị trí dừng (m)':<18} {'Thời gian (s)':<15} {'Giảm tốc':<10}"
    print(f"\n{header}")
    print("-" * 80)

    print(f"{'Lý tưởng (không nhiễu)':<35} "
          f"{ideal_result['final_actual_position']:<18.4f} "
          f"{ideal_result['final_time']:<15.2f} "
          f"{ideal_result['reduction_count']:<10}")

    print(f"{'Có nhiễu (ví dụ)':<35} "
          f"{noisy_result['final_actual_position']:<18.4f} "
          f"{noisy_result['final_time']:<15.2f} "
          f"{noisy_result['reduction_count']:<10}")

    final_positions = [r['final_actual_position'] for r in all_results]
    final_times = [r['final_time'] for r in all_results]
    avg_reductions = np.mean([r['reduction_count'] for r in all_results])

    print(f"{'TB ' + str(NUM_SIMULATIONS) + ' lần':<35} "
          f"{np.mean(final_positions):<18.4f} "
          f"{np.mean(final_times):<15.2f} "
          f"{avg_reductions:<10.1f}")

    print("-" * 80)

    print(f"\n📊 THỐNG KÊ VỊ TRÍ DỪNG ({NUM_SIMULATIONS} lần):")
    print(f"   • Mục tiêu:               {target_distance:.4f} m")
    print(f"   • Trung bình:             {np.mean(final_positions):.4f} m")
    print(f"   • Độ lệch chuẩn:         {np.std(final_positions):.4f} m")
    print(f"   • Min:                    {np.min(final_positions):.4f} m")
    print(f"   • Max:                    {np.max(final_positions):.4f} m")
    print(f"   • Sai lệch TB vs lý tưởng: "
          f"{abs(np.mean(final_positions) - ideal_result['final_actual_position']):.4f} m")

    noisy_count = sum(1 for r in all_results if r['noise_enabled'])
    print(f"\n   • Số lần có nhiễu:        {noisy_count}/{NUM_SIMULATIONS}")

    # Chi tiết từng lần
    print(f"\n{'Lần':<6} {'Nhiễu':<12} {'Vị trí dừng (m)':<18} {'Thời gian (s)':<15} {'Giảm tốc':<10}")
    print("-" * 65)
    for r in all_results:
        noise_str = "CÓ" if r['noise_enabled'] else "Không"
        print(f"{r['run_index']:<6} {noise_str:<12} "
              f"{r['final_actual_position']:<18.4f} "
              f"{r['final_time']:<15.2f} "
              f"{r['reduction_count']:<10}")

    print("=" * 80 + "\n")


def main():
    """
    Chương trình chính
    """
    print("\n")
    print("╔" + "═" * 68 + "╗")
    print("║" + " " * 8 + "CHƯƠNG TRÌNH MÔ PHỎNG HỆ THỐNG PHANH ĐỘNG V2" + " " * 13 + "║")
    print("║" + " " * 18 + "(Có mô phỏng nhiễu cảm biến)" + " " * 21 + "║")
    print("╚" + "═" * 68 + "╝")

    try:
        # ---- Thông số hệ thống ----
        print("\n📥 NHẬP THÔNG SỐ HỆ THỐNG:")

        k = float(input("   • Hệ số giảm tốc K (0 < K < 1): "))
        if not (0 < k < 1):
            print("   ❌ Lỗi: K phải nằm trong khoảng (0, 1)")
            return

        sampling = int(input("   • Khoảng lấy mẫu (giây): "))
        if sampling <= 0:
            print("   ❌ Lỗi: Khoảng lấy mẫu phải > 0")
            return

        tolerance = float(input("   • Sai số cho phép (%): "))
        if tolerance <= 0:
            print("   ❌ Lỗi: Sai số phải > 0")
            return

        # ---- Thông số nhiễu ----
        print("\n📥 NHẬP THÔNG SỐ NHIỄU:")

        noise_prob = float(input("   • Xác suất nhiễu xảy ra mỗi lần mô phỏng (0-1, ví dụ 0.5 = 50%): "))
        if not (0 <= noise_prob <= 1):
            print("   ❌ Lỗi: Xác suất phải nằm trong [0, 1]")
            return

        noise_pos_ratio = float(input("   • Vị trí xảy ra nhiễu (tỉ lệ quãng đường, ví dụ 0.667 = 2/3): "))
        if not (0 < noise_pos_ratio < 1):
            print("   ❌ Lỗi: Tỉ lệ vị trí phải nằm trong (0, 1)")
            return

        noise_meas_pct = float(input("   • Giá trị đo được khi nhiễu (% giá trị thực, ví dụ 80 = 80%): "))
        if noise_meas_pct <= 0:
            print("   ❌ Lỗi: Phần trăm phải > 0")
            return

        # ---- Thông số cố định ----
        target_distance = 50  # m
        initial_velocity = 5  # m/s

        print(f"\n   ℹ️  Thông số cố định:")
        print(f"       - Quãng đường mục tiêu: {target_distance} m")
        print(f"       - Vận tốc ban đầu: {initial_velocity} m/s")

        print(f"\n   📋 TÓM TẮT CẤU HÌNH NHIỄU:")
        print(f"       - Xác suất nhiễu: {noise_prob * 100:.0f}%")
        print(f"       - Vị trí bắt đầu nhiễu: {noise_pos_ratio * target_distance:.2f} m "
              f"({noise_pos_ratio * 100:.1f}% quãng đường)")
        print(f"       - Giá trị đo khi nhiễu: {noise_meas_pct}% giá trị thực")
        if noise_meas_pct < 100:
            print(f"       → Cảm biến đo THẤP hơn thực tế → xe có xu hướng VƯỢT QUÁ đích")
        elif noise_meas_pct > 100:
            print(f"       → Cảm biến đo CAO hơn thực tế → xe có xu hướng DỪNG TRƯỚC đích")
        else:
            print(f"       → Nhiễu không ảnh hưởng (đo = thực tế)")

        # ---- Chạy mô phỏng ----
        noise_params = {
            'probability': noise_prob,
            'position_ratio': noise_pos_ratio,
            'measurement_percent': noise_meas_pct
        }

        ideal_result, noisy_result, all_results = run_simulations(
            target_distance, initial_velocity, sampling, k, tolerance,
            noise_prob, noise_pos_ratio, noise_meas_pct
        )

        # In tóm tắt
        print_summary(ideal_result, noisy_result, all_results, target_distance)

        # Vẽ đồ thị
        print("📊 Đang vẽ đồ thị...")
        plot_results(ideal_result, noisy_result, all_results,
                     target_distance, sampling, k, noise_params)

    except ValueError:
        print("   ❌ Lỗi: Vui lòng nhập các giá trị số hợp lệ!")
    except KeyboardInterrupt:
        print("\n\n   ⚠️  Chương trình bị dừng bởi người dùng")
    except Exception as e:
        import traceback
        print(f"   ❌ Lỗi: {str(e)}")
        traceback.print_exc()


if __name__ == "__main__":
    main()
