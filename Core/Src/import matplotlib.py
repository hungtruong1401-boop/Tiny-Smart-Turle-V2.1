import matplotlib.pyplot as plt
import numpy as np
import random


def simulate_braking(
    target_distance,
    initial_velocity,
    sampling_interval,
    reduction_factor,
    tolerance_percent,
    noise_enabled=False,
    noise_probability=0.0,
    noise_position_ratio=2/3,
    noise_measured_percent=100.0,
    hold_after_settled=False,
    hold_duration=20,
    seed=None
):
    """
    Mô phỏng phanh động với nhiễu đo vị trí.
    - Nhiễu chỉ tác động tại THỜI ĐIỂM LẤY MẪU.
    - Nếu hold_after_settled=True: sau khi đạt xác lập, đồ thị đi ngang thêm hold_duration mẫu.
    """
    if seed is not None:
        random.seed(seed)

    tolerance_distance = (tolerance_percent / 100.0) * target_distance

    true_position = 0.0
    measured_position = 0.0
    current_velocity = initial_velocity
    current_time = 0.0

    noise_triggered_for_run = noise_enabled and (random.random() < noise_probability)
    noise_applied = False
    noise_position = noise_position_ratio * target_distance

    t_hist = [current_time]
    pos_measured_hist = [measured_position]
    noise_events = []

    while (target_distance - measured_position) > tolerance_distance:
        distance_step = current_velocity * sampling_interval

        # điều khiển theo vị trí đo
        if (measured_position + distance_step) > target_distance:
            current_velocity *= reduction_factor
        else:
            prev_true = true_position
            true_position += distance_step
            current_time += sampling_interval  # đúng mốc sample

            measured_candidate = measured_position + distance_step

            # nhiễu tác động đúng tại sample khi vượt ngưỡng vị trí nhiễu
            if noise_triggered_for_run and (not noise_applied):
                if prev_true < noise_position <= true_position:
                    measured_candidate = (noise_measured_percent / 100.0) * true_position
                    noise_applied = True
                    noise_events.append({
                        "time": current_time,
                        "true_position": true_position,
                        "measured_position": measured_candidate
                    })

            measured_position = measured_candidate

            t_hist.append(current_time)
            pos_measured_hist.append(measured_position)

            if len(t_hist) > 200000:
                break

    # giữ ngang sau xác lập (cho case lý tưởng theo yêu cầu)
    if hold_after_settled and len(t_hist) > 0:
        final_y = pos_measured_hist[-1]
        for _ in range(hold_duration):
            current_time += sampling_interval
            t_hist.append(current_time)
            pos_measured_hist.append(final_y)

    return {
        "t_hist": t_hist,
        "pos_measured_hist": pos_measured_hist,
        "noise_applied": noise_applied,
        "noise_events": noise_events
    }


def run_n_simulations(
    n_runs,
    target_distance,
    initial_velocity,
    sampling_interval,
    reduction_factor,
    tolerance_percent,
    noise_probability,
    noise_position_ratio,
    noise_measured_percent
):
    runs = []
    for i in range(n_runs):
        r = simulate_braking(
            target_distance=target_distance,
            initial_velocity=initial_velocity,
            sampling_interval=sampling_interval,
            reduction_factor=reduction_factor,
            tolerance_percent=tolerance_percent,
            noise_enabled=True,
            noise_probability=noise_probability,
            noise_position_ratio=noise_position_ratio,
            noise_measured_percent=noise_measured_percent,
            hold_after_settled=False,
            seed=i + 1
        )
        runs.append(r)
    return runs


def compute_average_curve(runs, sampling_interval):
    max_time = max(r["t_hist"][-1] for r in runs)
    t_common = np.arange(0, max_time + sampling_interval, sampling_interval)

    y_all = []
    for r in runs:
        y_interp = np.interp(t_common, r["t_hist"], r["pos_measured_hist"])
        y_all.append(y_interp)

    y_avg = np.mean(np.array(y_all), axis=0)
    return t_common, y_avg


def get_one_run_with_noise_or_fallback(runs):
    for r in runs:
        if r["noise_applied"]:
            return r
    return runs[0]  # fallback nếu xác suất thấp khiến không run nào dính nhiễu


def plot_v5(
    noisy_run,
    ideal_run,
    avg_10,
    avg_50,
    avg_100,
    target_distance
):
    """
    5 đồ thị xếp dọc đúng thứ tự yêu cầu:
    1) khi có nhiễu
    2) khi không nhiễu (lý tưởng, giữ ngang sau xác lập)
    3) trung bình 10 lần
    4) trung bình 50 lần
    5) trung bình 100 lần
    """
    fig, axes = plt.subplots(5, 1, figsize=(12, 22))

    # (1) Có nhiễu
    ax = axes[0]
    ax.grid(True, alpha=0.3)
    ax.plot(noisy_run["t_hist"], noisy_run["pos_measured_hist"], color="tab:orange", linewidth=2, label="Có nhiễu")
    ax.axhline(target_distance, color="red", linestyle="--", linewidth=1.2, label=f"Đích {target_distance} m")
    if noisy_run["noise_events"]:
        ne = noisy_run["noise_events"][0]
        ax.plot(ne["time"], ne["measured_position"], "r*", markersize=12, label="Điểm nhiễu @sample")
    ax.set_title("1) Đồ thị khi có nhiễu")
    ax.set_xlabel("Thời gian (s)")
    ax.set_ylabel("Vị trí đo (m)")
    ax.legend(loc="lower right")

    # (2) Không nhiễu lý tưởng + đi ngang sau xác lập
    ax = axes[1]
    ax.grid(True, alpha=0.3)
    ax.plot(ideal_run["t_hist"], ideal_run["pos_measured_hist"], color="tab:blue", linewidth=2, label="Không nhiễu (lý tưởng)")
    ax.axhline(target_distance, color="red", linestyle="--", linewidth=1.2, label=f"Đích {target_distance} m")
    ax.set_title("2) Đồ thị không nhiễu (lý tưởng) và đi ngang sau xác lập")
    ax.set_xlabel("Thời gian (s)")
    ax.set_ylabel("Vị trí đo (m)")
    ax.legend(loc="lower right")

    # (3) TB 10
    t10, y10 = avg_10
    ax = axes[2]
    ax.grid(True, alpha=0.3)
    ax.plot(t10, y10, color="black", linewidth=2.5, label="Trung bình 10 lần")
    ax.axhline(target_distance, color="red", linestyle="--", linewidth=1.2)
    ax.set_title("3) Đồ thị trung bình của 10 lần chạy")
    ax.set_xlabel("Thời gian (s)")
    ax.set_ylabel("Vị trí trung bình (m)")
    ax.legend(loc="lower right")

    # (4) TB 50
    t50, y50 = avg_50
    ax = axes[3]
    ax.grid(True, alpha=0.3)
    ax.plot(t50, y50, color="purple", linewidth=2.5, label="Trung bình 50 lần")
    ax.axhline(target_distance, color="red", linestyle="--", linewidth=1.2)
    ax.set_title("4) Đồ thị trung bình của 50 lần chạy")
    ax.set_xlabel("Thời gian (s)")
    ax.set_ylabel("Vị trí trung bình (m)")
    ax.legend(loc="lower right")

    # (5) TB 100
    t100, y100 = avg_100
    ax = axes[4]
    ax.grid(True, alpha=0.3)
    ax.plot(t100, y100, color="green", linewidth=2.5, label="Trung bình 100 lần")
    ax.axhline(target_distance, color="red", linestyle="--", linewidth=1.2)
    ax.set_title("5) Đồ thị trung bình của 100 lần chạy")
    ax.set_xlabel("Thời gian (s)")
    ax.set_ylabel("Vị trí trung bình (m)")
    ax.legend(loc="lower right")

    fig.suptitle("PHIÊN BẢN V5 - 5 ĐỒ THỊ XẾP DỌC THEO YÊU CẦU", fontsize=14, fontweight="bold", y=0.995)
    plt.tight_layout(rect=[0, 0, 1, 0.992])
    plt.show()


def main():
    print("=== VERSION V5 ===")
    print("Chạy mô phỏng 10/50/100 lần + vẽ 5 đồ thị xếp dọc theo yêu cầu")

    try:
        # Input hệ thống
        k = float(input("Nhập hệ số giảm tốc K (0 < K < 1): "))
        sampling = int(input("Nhập khoảng lấy mẫu (s): "))
        tolerance = float(input("Nhập sai số cho phép (%): "))

        # Input nhiễu
        noise_probability_percent = float(input("Xác suất nhiễu mỗi lần chạy (%): "))
        noise_position_ratio = float(input("Vị trí nhiễu theo tỉ lệ quãng đường (vd 0.6667): "))
        noise_measured_percent = float(input("Khi nhiễu, giá trị đo = ? % giá trị lý tưởng: "))

        # Validate
        if not (0 < k < 1):
            raise ValueError("K phải trong (0,1)")
        if sampling <= 0:
            raise ValueError("sampling phải > 0")
        if tolerance <= 0:
            raise ValueError("tolerance phải > 0")
        if not (0 <= noise_probability_percent <= 100):
            raise ValueError("xác suất nhiễu phải trong [0,100]")
        if not (0 < noise_position_ratio <= 1):
            raise ValueError("tỉ lệ vị trí nhiễu phải trong (0,1]")
        if noise_measured_percent <= 0:
            raise ValueError("% đo khi nhiễu phải > 0")

        target_distance = 50
        initial_velocity = 5

        noise_probability = noise_probability_percent / 100.0

        # 1) Một run có nhiễu (lấy từ tập 10 lần cho nhanh)
        runs_10 = run_n_simulations(
            n_runs=10,
            target_distance=target_distance,
            initial_velocity=initial_velocity,
            sampling_interval=sampling,
            reduction_factor=k,
            tolerance_percent=tolerance,
            noise_probability=noise_probability,
            noise_position_ratio=noise_position_ratio,
            noise_measured_percent=noise_measured_percent
        )
        noisy_run = get_one_run_with_noise_or_fallback(runs_10)

        # 2) Run lý tưởng không nhiễu, giữ ngang sau xác lập
        ideal_run = simulate_braking(
            target_distance=target_distance,
            initial_velocity=initial_velocity,
            sampling_interval=sampling,
            reduction_factor=k,
            tolerance_percent=tolerance,
            noise_enabled=False,
            hold_after_settled=True,
            hold_duration=20
        )

        # 3) Trung bình 10/50/100
        avg_10 = compute_average_curve(runs_10, sampling)

        runs_50 = run_n_simulations(
            n_runs=50,
            target_distance=target_distance,
            initial_velocity=initial_velocity,
            sampling_interval=sampling,
            reduction_factor=k,
            tolerance_percent=tolerance,
            noise_probability=noise_probability,
            noise_position_ratio=noise_position_ratio,
            noise_measured_percent=noise_measured_percent
        )
        avg_50 = compute_average_curve(runs_50, sampling)

        runs_100 = run_n_simulations(
            n_runs=100,
            target_distance=target_distance,
            initial_velocity=initial_velocity,
            sampling_interval=sampling,
            reduction_factor=k,
            tolerance_percent=tolerance,
            noise_probability=noise_probability,
            noise_position_ratio=noise_position_ratio,
            noise_measured_percent=noise_measured_percent
        )
        avg_100 = compute_average_curve(runs_100, sampling)

        # Vẽ 5 đồ thị dọc
        plot_v5(
            noisy_run=noisy_run,
            ideal_run=ideal_run,
            avg_10=avg_10,
            avg_50=avg_50,
            avg_100=avg_100,
            target_distance=target_distance
        )

        print("✅ Hoàn tất V5.")
        print(f"   - Run nhiễu (trong nhóm 10): {'có nhiễu thực sự' if noisy_run['noise_applied'] else 'fallback (chưa kích hoạt nhiễu)'}")
        print(f"   - Số run có nhiễu trong 10 lần: {sum(r['noise_applied'] for r in runs_10)}/10")
        print(f"   - Số run có nhiễu trong 50 lần: {sum(r['noise_applied'] for r in runs_50)}/50")
        print(f"   - Số run có nhiễu trong 100 lần: {sum(r['noise_applied'] for r in runs_100)}/100")

    except Exception as e:
        print(f"❌ Lỗi: {e}")


if __name__ == "__main__":
    main()0.7
