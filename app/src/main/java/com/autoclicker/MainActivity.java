package com.autoclicker;

import android.app.Activity;
import android.content.Intent;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.view.Gravity;
import android.widget.*;
import java.io.*;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

public class MainActivity extends Activity {
    private static final int EXPORT=41,IMPORT=42;
    private final ExecutorService worker=Executors.newSingleThreadExecutor();
    private File helper,sequence;
    private TextView status,count;
    private Button record,play;
    private Spinner mode;
    private EditText repeats;
    private boolean busy;

    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        sequence=new File(getFilesDir(),"sequence.tseq");
        helper=new File(getFilesDir(),"touchseq");
        LinearLayout root=new LinearLayout(this);
        root.setOrientation(1);root.setPadding(dp(18),dp(20),dp(18),dp(20));root.setBackgroundColor(0xfff3f5f8);
        ScrollView scroll=new ScrollView(this);scroll.addView(root);
        TextView title=new TextView(this);title.setText("AutoClicker | ضبط و بازپخش");title.setTextSize(22);title.setTextColor(0xff17283e);title.setGravity(Gravity.CENTER);title.setPadding(0,0,0,dp(12));root.addView(title,new LinearLayout.LayoutParams(-1,-2));
        TextView intro=new TextView(this);intro.setText("ضبط لمس‌های نقطه‌ای در تمام برنامه‌ها؛ حداکثر ۲۰ ثانیه. حرکت انگشت و کشیدن صفحه ذخیره نمی‌شود. برای ضبط و بازپخش، دسترسی روت لازم است.");intro.setTextSize(14);intro.setTextColor(0xff394b60);intro.setPadding(0,0,0,dp(16));root.addView(intro);
        record=button("شروع ضبط ۲۰ ثانیه‌ای",0xff1769aa);root.addView(record);record.setOnClickListener(v->startRecord());
        count=new TextView(this);count.setText("تعداد کلیک ذخیره‌شده: "+readCount());count.setTextSize(16);count.setTextColor(0xff24364b);count.setPadding(0,dp(14),0,dp(8));root.addView(count);
        root.addView(label("روش بازپخش"));
        mode=new Spinner(this);mode.setAdapter(new ArrayAdapter<String>(this,android.R.layout.simple_spinner_dropdown_item,new String[]{"حداکثر سرعت عملی","با فاصله‌های زمانی مشابه ضبط"}));root.addView(mode,new LinearLayout.LayoutParams(-1,dp(48)));
        root.addView(label("تعداد تکرار"));
        repeats=new EditText(this);repeats.setSingleLine(true);repeats.setInputType(2);repeats.setText("1");root.addView(repeats,new LinearLayout.LayoutParams(-1,dp(48)));
        play=button("اجرای سناریوی ذخیره‌شده",0xff16834a);root.addView(play);play.setOnClickListener(v->startPlayback());
        Button export=button("ذخیره فایل ضبط‌شده در حافظه",0xff596b80);root.addView(export);export.setOnClickListener(v->{if(!sequence.exists()){toast("هنوز ضبطی وجود ندارد.");return;}Intent i=new Intent(Intent.ACTION_CREATE_DOCUMENT);i.setType("application/octet-stream");i.putExtra(Intent.EXTRA_TITLE,"touch-sequence.tseq");startActivityForResult(i,EXPORT);});
        Button load=button("بارگذاری فایل ضبط‌شده",0xff596b80);root.addView(load);load.setOnClickListener(v->{Intent i=new Intent(Intent.ACTION_OPEN_DOCUMENT);i.setType("*/*");i.addCategory(Intent.CATEGORY_OPENABLE);startActivityForResult(i,IMPORT);});
        status=new TextView(this);status.setText("وضعیت: آماده");status.setTextSize(14);status.setTextColor(0xff24364b);status.setPadding(0,dp(18),0,0);root.addView(status);
        setContentView(scroll);extractHelper();
    }
    private void startRecord(){if(ready())runHelper(new String[]{"--record",sequence.getAbsolutePath(),"20"},"در حال ضبط؛ لمس‌های موردنظر را انجام بده...");}
    private void startPlayback(){
        if(!ready())return;if(!sequence.exists()){toast("ابتدا یک سناریو ضبط یا بارگذاری کن.");return;}
        int n=1;try{n=Integer.parseInt(repeats.getText().toString().trim());}catch(Exception ignored){}
        if(n<1||n>1000){toast("تعداد تکرار باید بین ۱ تا ۱۰۰۰ باشد.");return;}
        runHelper(new String[]{"--play",sequence.getAbsolutePath(),mode.getSelectedItemPosition()==0?"fast":"timed",String.valueOf(n)},"در حال بازپخش...");
    }
    private boolean ready(){if(busy){toast("عملیات قبلی هنوز تمام نشده.");return false;}if(!helper.exists())extractHelper();if(!helper.exists()){toast("فایل اجرایی در APK موجود نیست.");return false;}return true;}
    private void runHelper(String[] args,String message){
        busy=true;record.setEnabled(false);play.setEnabled(false);status.setText("وضعیت: "+message);
        worker.execute(()->{
            String output="";int exit=-1;
            try{
                String source=helper.getAbsolutePath();
                Process cp=new ProcessBuilder("su","-c","cp '"+source+"' /data/local/tmp/autoclicker-touchseq && chmod 755 /data/local/tmp/autoclicker-touchseq").redirectErrorStream(true).start();cp.waitFor();
                StringBuilder cmd=new StringBuilder("/data/local/tmp/autoclicker-touchseq");
                for(String a:args)cmd.append(" '").append(a.replace("'","")).append("'");
                Process p=new ProcessBuilder("su","-c",cmd.toString()).redirectErrorStream(true).start();
                BufferedReader br=new BufferedReader(new InputStreamReader(p.getInputStream()));String line;StringBuilder out=new StringBuilder();while((line=br.readLine())!=null)out.append(line).append("\n");
                exit=p.waitFor();output=out.toString();
            }catch(Exception e){output=e.toString();}
            final String result=output;final int code=exit;
            runOnUiThread(()->{busy=false;record.setEnabled(true);play.setEnabled(true);count.setText("تعداد کلیک ذخیره‌شده: "+readCount());status.setText("وضعیت: "+(code==0?"پایان موفق":"خطا")+(result.trim().isEmpty()?"":"\n"+result.trim()));if(code!=0)toast("عملیات انجام نشد؛ روت و دسترسی event/uinput را بررسی کن.");});
        });
    }
    private void extractHelper(){
        try(InputStream in=getAssets().open("touchseq/"+Build.SUPPORTED_ABIS[0]);FileOutputStream out=new FileOutputStream(helper)){
            byte[] b=new byte[8192];int n;while((n=in.read(b))>0)out.write(b,0,n);helper.setExecutable(true);
        }catch(Exception e){if(status!=null)status.setText("فایل اجرایی پیدا نشد: "+e.getMessage());}
    }
    private int readCount(){
        if(sequence==null||!sequence.exists())return 0;
        try(DataInputStream d=new DataInputStream(new FileInputStream(sequence))){byte[] m=new byte[8];d.readFully(m);int n=Integer.reverseBytes(d.readInt());return n>=0&&n<100000?n:0;}catch(Exception e){return 0;}
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);if(result!=RESULT_OK||data==null||data.getData()==null)return;Uri uri=data.getData();
        try{
            if(request==EXPORT){try(InputStream in=new FileInputStream(sequence);OutputStream out=getContentResolver().openOutputStream(uri)){copy(in,out);}toast("فایل سناریو ذخیره شد.");}
            else if(request==IMPORT){File temp=new File(getFilesDir(),"sequence.tmp");try(InputStream in=getContentResolver().openInputStream(uri);OutputStream out=new FileOutputStream(temp)){copy(in,out);}if(readValid(temp)){if(sequence.exists())sequence.delete();temp.renameTo(sequence);count.setText("تعداد کلیک ذخیره‌شده: "+readCount());toast("سناریو بارگذاری شد.");}else{temp.delete();toast("فایل سناریو معتبر نیست.");}}
        }catch(Exception e){toast("خطای فایل: "+e.getMessage());}
    }
    private boolean readValid(File f){
        try(DataInputStream d=new DataInputStream(new FileInputStream(f))){byte[] m=new byte[8];d.readFully(m);String s=new String(m,"US-ASCII");int n=Integer.reverseBytes(d.readInt());return s.startsWith("TSEQ")&&n>0&&n<100000&&f.length()>=28L+16L*n;}catch(Exception e){return false;}
    }
    private void copy(InputStream in,OutputStream out)throws IOException{if(out==null)throw new IOException("فایل مقصد باز نشد");byte[] b=new byte[8192];int n;while((n=in.read(b))>0)out.write(b,0,n);}
    private Button button(String s,int color){Button b=new Button(this);b.setText(s);b.setTextSize(14);b.setAllCaps(false);b.setTextColor(-1);b.setBackgroundTintList(android.content.res.ColorStateList.valueOf(color));LinearLayout.LayoutParams p=new LinearLayout.LayoutParams(-1,dp(52));p.setMargins(0,dp(5),0,dp(5));b.setLayoutParams(p);return b;}
    private TextView label(String s){TextView t=new TextView(this);t.setText(s);t.setTextSize(14);t.setTextColor(0xff24364b);t.setPadding(0,dp(12),0,0);return t;}
    private int dp(float x){return(int)(x*getResources().getDisplayMetrics().density+.5f);}
    private void toast(String s){Toast.makeText(this,s,Toast.LENGTH_LONG).show();}
    @Override protected void onDestroy(){super.onDestroy();worker.shutdown();}
}